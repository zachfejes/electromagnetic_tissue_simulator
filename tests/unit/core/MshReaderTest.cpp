#include "ets/core/MshReader.hpp"

#include "TestFixtures.hpp"
#include "ets/core/BoxMeshGenerator.hpp"
#include "ets/core/BoxMeshSpec.hpp"
#include "ets/core/FileError.hpp"
#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/MeshFormatError.hpp"
#include "ets/core/MeshIndex.hpp"
#include "ets/core/MeshValidationError.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace {

using ::testing::DoubleNear;
using ::testing::ElementsAre;
using ::testing::FieldsAre;
using ::testing::Optional;

// Coordinates are parsed from short decimals and scaled once: rounding only.
constexpr double POSITION_TOLERANCE = 1e-12;

std::filesystem::path fixture(const std::string &name) {
  return ets::test::FIXTURE_DIRECTORY / "mesh" / name;
}

// Names a parameterised case after its fixture file, keeping letters and digits.
std::string caseName(const std::string &fixtureName) {
  std::string name;
  for (const char character : fixtureName) {
    if (std::isalnum(static_cast<unsigned char>(character)) != 0) {
      name += character;
    }
  }
  return name;
}

auto at(double x, double y, double z) {
  return FieldsAre(DoubleNear(x, POSITION_TOLERANCE), DoubleNear(y, POSITION_TOLERANCE),
                   DoubleNear(z, POSITION_TOLERANCE));
}

// two-tetrahedra.msh: Gmsh nodes 10, 20, 30, 40, 50 (and 99, used only by an
// ignored point element); tetrahedra 205 = (20, 30, 40, 50) and 101 = (10, 20, 30, 40)
// in group "copper" (tag 1); triangle 300 = (10, 20, 30) in group "terminal"
// (tag 2); groups "edge" and "corner" are on a line and a point.

TEST(MshReaderValidFile, ReadsVolumeAndSurfaceGroupsInFileOrderAndIgnoresOthers) {
  const ets::TetrahedralMesh mesh = ets::readMsh(fixture("two-tetrahedra.msh"));

  EXPECT_THAT(mesh.regions(),
              ElementsAre(FieldsAre("terminal", ets::RegionKind::Surface, Optional(2)),
                          FieldsAre("copper", ets::RegionKind::Volume, Optional(1))));
}

TEST(MshReaderValidFile, KeepsTetrahedronNodesInAscendingTagOrderAndDropsOthers) {
  const ets::TetrahedralMesh mesh = ets::readMsh(fixture("two-tetrahedra.msh"));

  EXPECT_THAT(mesh.nodes(), ElementsAre(at(0.0, 0.0, 0.0), at(10.0, 0.0, 0.0), at(0.0, 10.0, 0.0),
                                        at(0.0, 0.0, 10.0), at(10.0, 10.0, 10.0)));
}

TEST(MshReaderValidFile, ScalesCoordinatesByTheLengthScale) {
  constexpr double MILLIMETRES = 1e-3;

  const ets::TetrahedralMesh mesh = ets::readMsh(fixture("two-tetrahedra.msh"), MILLIMETRES);

  EXPECT_THAT(mesh.nodes(), ElementsAre(at(0.0, 0.0, 0.0), at(0.01, 0.0, 0.0), at(0.0, 0.01, 0.0),
                                        at(0.0, 0.0, 0.01), at(0.01, 0.01, 0.01)));
}

TEST(MshReaderValidFile, ReadsTetrahedraInFileOrderWithRenumberedNodes) {
  constexpr ets::RegionIndex COPPER = 1;

  const ets::TetrahedralMesh mesh = ets::readMsh(fixture("two-tetrahedra.msh"));

  EXPECT_THAT(mesh.tetrahedra(), ElementsAre(FieldsAre(ElementsAre(1U, 2U, 3U, 4U), COPPER),
                                             FieldsAre(ElementsAre(0U, 1U, 2U, 3U), COPPER)));
}

TEST(MshReaderValidFile, ReadsTrianglesInTheirSurfaceGroup) {
  constexpr ets::RegionIndex TERMINAL = 0;

  const ets::TetrahedralMesh mesh = ets::readMsh(fixture("two-tetrahedra.msh"));

  EXPECT_THAT(mesh.boundaryTriangles(), ElementsAre(FieldsAre(ElementsAre(0U, 1U, 2U), TERMINAL)));
}

TEST(MshReaderValidFile, IgnoresTrianglesInNoSurfaceGroup) {
  // The triangle's surface entity has no physical group (D-63).
  const ets::TetrahedralMesh mesh = ets::readMsh(fixture("ungrouped-triangle.msh"));

  EXPECT_THAT(mesh.regions(),
              ElementsAre(FieldsAre("copper", ets::RegionKind::Volume, Optional(1))));
  EXPECT_THAT(mesh.boundaryTriangles(), ::testing::IsEmpty());
}

// gmsh-written-box.msh was written by Gmsh 4.15.2's own .msh writer from this
// generated box (see fixtures/mesh/README.md), so it checks the reader against
// genuine Gmsh output. The generator, tested on its own, is the reference.
ets::BoxMeshSpec gmshWrittenBoxSpec() {
  return ets::BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "copper", .thickness = 0.001, .cells = 1},
                 {.name = "air", .thickness = 0.002, .cells = 1}},
      .crossSectionSize = {0.002, 0.003},
      .crossSectionCells = {1, 1},
      .transform = std::nullopt,
      .perturbation = std::nullopt,
  };
}

// Each element as its node indices and region name, so meshes whose element and
// region orders differ can be compared.
template <typename Element>
std::vector<std::pair<std::vector<ets::NodeIndex>, std::string>>
describe(std::span<const Element> elements, const ets::TetrahedralMesh &mesh) {
  std::vector<std::pair<std::vector<ets::NodeIndex>, std::string>> described;
  for (const Element &element : elements) {
    described.emplace_back(std::vector<ets::NodeIndex>(element.nodes.begin(), element.nodes.end()),
                           mesh.regions()[element.region].name);
  }
  return described;
}

TEST(MshReaderGmshWrittenFile, MatchesTheGeneratedMeshItWasWrittenFrom) {
  // Gmsh writes coordinates with 16 or 17 significant digits.
  constexpr double RELATIVE_TOLERANCE = 1e-15;
  const ets::TetrahedralMesh expected = ets::generateBoxMesh(gmshWrittenBoxSpec());

  const ets::TetrahedralMesh mesh = ets::readMsh(fixture("gmsh-written-box.msh"));

  ASSERT_EQ(mesh.nodes().size(), expected.nodes().size());
  for (std::size_t node = 0; node < mesh.nodes().size(); ++node) {
    EXPECT_THAT(mesh.nodes()[node],
                FieldsAre(DoubleNear(expected.nodes()[node].x, RELATIVE_TOLERANCE),
                          DoubleNear(expected.nodes()[node].y, RELATIVE_TOLERANCE),
                          DoubleNear(expected.nodes()[node].z, RELATIVE_TOLERANCE)));
  }
  EXPECT_THAT(describe(mesh.tetrahedra(), mesh),
              ::testing::UnorderedElementsAreArray(describe(expected.tetrahedra(), expected)));
  EXPECT_THAT(
      describe(mesh.boundaryTriangles(), mesh),
      ::testing::UnorderedElementsAreArray(describe(expected.boundaryTriangles(), expected)));
}

class MshReaderEquivalentFile : public ::testing::TestWithParam<std::string> {};

TEST_P(MshReaderEquivalentFile, ReadsTheSameMeshAsThePlainFile) {
  const ets::TetrahedralMesh mesh = ets::readMsh(fixture(GetParam()));

  EXPECT_THAT(mesh.nodes(), ElementsAre(at(0.0, 0.0, 0.0), at(10.0, 0.0, 0.0), at(0.0, 10.0, 0.0),
                                        at(0.0, 0.0, 10.0), at(10.0, 10.0, 10.0)));
  EXPECT_THAT(mesh.tetrahedra(), ElementsAre(FieldsAre(ElementsAre(1U, 2U, 3U, 4U), 1U),
                                             FieldsAre(ElementsAre(0U, 1U, 2U, 3U), 1U)));
  EXPECT_THAT(mesh.boundaryTriangles(), ElementsAre(FieldsAre(ElementsAre(0U, 1U, 2U), 0U)));
}

// The same mesh with Windows line endings and trailing spaces (D-89), with an
// extra section to skip and blank lines between sections (D-55), with
// parametric node coordinates, and without a final newline.
INSTANTIATE_TEST_SUITE_P(MshReader, MshReaderEquivalentFile,
                         ::testing::Values("two-tetrahedra-crlf.msh",
                                           "two-tetrahedra-extra-sections.msh",
                                           "two-tetrahedra-parametric.msh",
                                           "two-tetrahedra-no-final-newline.msh"),
                         [](const auto &paramInfo) { return caseName(paramInfo.param); });

struct FormatErrorCase {
  std::string fixtureName;
  std::optional<std::uint64_t> line;
  std::optional<std::uint64_t> gmshTag;
  std::string problem; // a fragment of the message saying what is wrong
};

class MshReaderMalformedFile : public ::testing::TestWithParam<FormatErrorCase> {};

TEST_P(MshReaderMalformedFile, ThrowsMeshFormatErrorAtTheProblem) {
  const FormatErrorCase &malformed = GetParam();
  const std::filesystem::path path = fixture(malformed.fixtureName);
  const std::string expectedPrefix =
      malformed.line.has_value()
          ? malformed.fixtureName + ", line " + std::to_string(*malformed.line) + ":"
          : malformed.fixtureName + ":";

  EXPECT_THAT([&path] { static_cast<void>(ets::readMsh(path)); },
              ::testing::Throws<ets::MeshFormatError>(::testing::AllOf(
                  ::testing::Property(&ets::MeshFormatError::fileLocation,
                                      FieldsAre(path, malformed.line, malformed.gmshTag)),
                  ::testing::Property(&ets::MeshFormatError::what,
                                      ::testing::AllOf(::testing::StartsWith(expectedPrefix),
                                                       ::testing::HasSubstr(malformed.problem))))));
}

INSTANTIATE_TEST_SUITE_P(
    MshReader, MshReaderMalformedFile,
    ::testing::Values(
        FormatErrorCase{"error-missing-nodes.msh", std::nullopt, std::nullopt, "missing $Nodes"},
        FormatErrorCase{"error-version-2.2.msh", 2, std::nullopt, "unsupported .msh version 2.2"},
        FormatErrorCase{"error-binary.msh", 2, std::nullopt,
                        "binary .msh files are not supported; save the mesh as ASCII "
                        "(Gmsh option Mesh.Binary = 0)"},
        FormatErrorCase{"error-unterminated-section.msh", 35, std::nullopt,
                        "$Elements has no $EndElements"},
        FormatErrorCase{"error-not-a-number.msh", 30, std::nullopt, "found \"zero\""},
        FormatErrorCase{"error-unsupported-element-type.msh", 43, std::nullopt,
                        "element type 11 is not supported"},
        FormatErrorCase{"error-partitioned.msh", 18, std::nullopt,
                        "$PartitionedEntities is not supported"},
        FormatErrorCase{"error-periodic.msh", 47, std::nullopt, "$Periodic is not supported"},
        FormatErrorCase{"error-undefined-node.msh", 45, 101, "node tag 60 is not in $Nodes"},
        FormatErrorCase{"error-duplicate-node-tag.msh", 30, std::nullopt,
                        "node tag 50 appears more than once"},
        FormatErrorCase{"error-duplicate-element-tag.msh", 45, std::nullopt,
                        "element tag 205 appears more than once"},
        FormatErrorCase{"error-unknown-entity.msh", 41, std::nullopt,
                        "entity (2, 8), which is not in $Entities"},
        FormatErrorCase{"error-truncated-section.msh", 18, std::nullopt,
                        "$Nodes ends before all its entries"},
        FormatErrorCase{"error-extra-line.msh", 10, std::nullopt,
                        "unexpected extra line in section $PhysicalNames"},
        FormatErrorCase{"error-text-outside-section.msh", 4, std::nullopt,
                        "unexpected text outside a section"},
        FormatErrorCase{"error-unquoted-name.msh", 9, std::nullopt, "in double quotes"},
        FormatErrorCase{"error-zero-tag.msh", 45, std::nullopt, "must be a positive integer"},
        FormatErrorCase{"error-trailing-values.msh", 42, std::nullopt,
                        "unexpected text after the expected values"},
        FormatErrorCase{"error-missing-value.msh", 30, std::nullopt,
                        "expected a z coordinate, found the end of the line"},
        FormatErrorCase{"error-partial-number.msh", 45, std::nullopt, "found \"205.5\""},
        FormatErrorCase{"error-undefined-triangle-node.msh", 42, 300,
                        "node tag 60 is not in $Nodes"}),
    [](const auto &paramInfo) { return caseName(paramInfo.param.fixtureName); });

struct ValidationErrorCase {
  std::string fixtureName;
  ets::MeshValidationError::Reason reason;
  ets::MeshValidationError::Item item;
  std::size_t index;
  std::optional<std::uint64_t> line;
  std::optional<std::uint64_t> gmshTag;
};

class MshReaderInvalidMesh : public ::testing::TestWithParam<ValidationErrorCase> {};

TEST_P(MshReaderInvalidMesh, ThrowsMeshValidationErrorWithItsFileLocation) {
  const ValidationErrorCase &invalid = GetParam();
  const std::filesystem::path path = fixture(invalid.fixtureName);
  const std::string expectedPrefix =
      invalid.line.has_value() ? invalid.fixtureName + ", line " + std::to_string(*invalid.line)
                               : invalid.fixtureName;

  EXPECT_THAT([&path] { static_cast<void>(ets::readMsh(path)); },
              ::testing::Throws<ets::MeshValidationError>(::testing::AllOf(
                  ::testing::Property(&ets::MeshValidationError::reason, invalid.reason),
                  ::testing::Property(&ets::MeshValidationError::item, invalid.item),
                  ::testing::Property(&ets::MeshValidationError::index, invalid.index),
                  ::testing::Property(&ets::MeshValidationError::fileLocation,
                                      Optional(FieldsAre(path, invalid.line, invalid.gmshTag))),
                  ::testing::Property(&ets::MeshValidationError::what,
                                      ::testing::StartsWith(expectedPrefix)))));
}

using Reason = ets::MeshValidationError::Reason;
using Item = ets::MeshValidationError::Item;

// Node and region indices are the mesh's: nodes in ascending tag order
// (10, 20, 30, 40, 50) and regions in $PhysicalNames order.
INSTANTIATE_TEST_SUITE_P(
    MshReader, MshReaderInvalidMesh,
    ::testing::Values(
        ValidationErrorCase{"invalid-ungrouped-tetrahedron.msh", Reason::UngroupedTetrahedron,
                            Item::Tetrahedron, 0, 44, 205},
        ValidationErrorCase{"invalid-tetrahedron-in-two-groups.msh", Reason::ElementInSeveralGroups,
                            Item::Tetrahedron, 0, 45, 205},
        ValidationErrorCase{"invalid-triangle-in-two-groups.msh", Reason::ElementInSeveralGroups,
                            Item::Triangle, 0, 43, 300},
        ValidationErrorCase{"invalid-unnamed-group.msh", Reason::UnnamedGroup, Item::Region, 0, 16,
                            7},
        ValidationErrorCase{"invalid-inverted-tetrahedron.msh", Reason::InvertedTetrahedron,
                            Item::Tetrahedron, 1, 45, 101},
        ValidationErrorCase{"invalid-triangle-off-the-volume.msh",
                            Reason::TriangleNotOnTetrahedronFace, Item::Triangle, 0, 42, 300},
        ValidationErrorCase{"invalid-triangle-not-a-face.msh", Reason::TriangleNotOnTetrahedronFace,
                            Item::Triangle, 0, 42, 300},
        ValidationErrorCase{"invalid-control-character-in-name.msh",
                            Reason::ControlCharacterInRegionName, Item::Region, 0, 8, 2},
        ValidationErrorCase{"invalid-utf8-name.msh", Reason::InvalidUtf8RegionName, Item::Region, 1,
                            9, 1},
        ValidationErrorCase{"invalid-empty-group.msh", Reason::EmptyRegion, Item::Region, 1, 9, 6},
        ValidationErrorCase{"invalid-not-a-number-coordinate.msh", Reason::NonFiniteCoordinate,
                            Item::Node, 3, 30, 40},
        ValidationErrorCase{"invalid-no-tetrahedra.msh", Reason::NoTetrahedra, Item::Mesh, 0,
                            std::nullopt, std::nullopt}),
    [](const auto &paramInfo) { return caseName(paramInfo.param.fixtureName); });

TEST(MshReaderUnreadableFile, ThrowsFileErrorNamingThePath) {
  const std::filesystem::path missing = fixture("no-such-file.msh");

  EXPECT_THAT([&missing] { static_cast<void>(ets::readMsh(missing)); },
              ::testing::Throws<ets::FileError>(::testing::Property(
                  &ets::FileError::what, ::testing::HasSubstr(missing.string()))));
}

class MshReaderInvalidLengthScale : public ::testing::TestWithParam<double> {};

TEST_P(MshReaderInvalidLengthScale, ThrowsInvalidArgumentError) {
  const double lengthScale = GetParam();

  EXPECT_THAT(
      [lengthScale] {
        static_cast<void>(ets::readMsh(fixture("two-tetrahedra.msh"), lengthScale));
      },
      ::testing::Throws<ets::InvalidArgumentError>(::testing::Property(
          &ets::InvalidArgumentError::what, ::testing::HasSubstr("lengthScale"))));
}

INSTANTIATE_TEST_SUITE_P(MshReader, MshReaderInvalidLengthScale,
                         ::testing::Values(0.0, -1e-3, std::numeric_limits<double>::quiet_NaN(),
                                           std::numeric_limits<double>::infinity()));

} // namespace
