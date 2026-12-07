#include "ets/core/TetrahedralMesh.hpp"

#include "ets/core/MeshIndex.hpp"
#include "ets/core/MeshValidationError.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

using ::testing::AllOf;
using ::testing::ElementsAre;
using ::testing::FieldsAre;
using ::testing::HasSubstr;
using ::testing::Optional;
using ::testing::Property;

using Reason = ets::MeshValidationError::Reason;
using Item = ets::MeshValidationError::Item;

// The parts of a mesh, so each test can override one part of a valid mesh.
struct MeshParts {
  std::vector<ets::Vector3> nodes;
  std::vector<ets::Tetrahedron> tetrahedra;
  std::vector<ets::Triangle> triangles;
  std::vector<ets::Region> regions;
};

// One positively oriented reference tetrahedron (Gmsh's reference element), in a
// volume region "copper", with its bottom face in a surface region "terminal".
MeshParts validParts() {
  return MeshParts{
      .nodes = {{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}},
      .tetrahedra = {{.nodes = {0, 1, 2, 3}, .region = 0}},
      .triangles = {{.nodes = {0, 1, 2}, .region = 1}},
      .regions = {{.name = "copper", .kind = ets::RegionKind::Volume, .gmshTag = 1},
                  {.name = "terminal", .kind = ets::RegionKind::Surface, .gmshTag = 2}},
  };
}

// Two positively oriented tetrahedra sharing the face (1, 2, 3); node 4 is at
// (1, 1, 1), so (1, 2, 3, 4) has triple product 2.
MeshParts twoTetrahedronParts() {
  MeshParts parts = validParts();
  parts.nodes.push_back({1.0, 1.0, 1.0});
  parts.tetrahedra.push_back({.nodes = {1, 2, 3, 4}, .region = 0});
  return parts;
}

ets::TetrahedralMesh build(MeshParts parts) {
  return {std::move(parts.nodes), std::move(parts.tetrahedra), std::move(parts.triangles),
          std::move(parts.regions)};
}

// Expects construction to throw MeshValidationError identifying the failed
// invariant and the item that broke it, with the item named in the message
// (for example "tetrahedron 2"). The lambda copies the parts, since
// GoogleTest calls it again to explain a failure.
void expectRejected(const MeshParts &parts, Reason expectedReason, Item expectedItem,
                    std::size_t expectedIndex, const std::string &expectedItemLabel) {
  EXPECT_THAT([&parts] { static_cast<void>(build(parts)); },
              ::testing::Throws<ets::MeshValidationError>(
                  AllOf(Property(&ets::MeshValidationError::reason, expectedReason),
                        Property(&ets::MeshValidationError::item, expectedItem),
                        Property(&ets::MeshValidationError::index, expectedIndex),
                        Property(&ets::MeshValidationError::what, HasSubstr(expectedItemLabel)))));
}

TEST(TetrahedralMeshConstruction, StoresNodes) {
  const ets::TetrahedralMesh mesh = build(validParts());

  EXPECT_THAT(mesh.nodes(), ElementsAre(FieldsAre(0.0, 0.0, 0.0), FieldsAre(1.0, 0.0, 0.0),
                                        FieldsAre(0.0, 1.0, 0.0), FieldsAre(0.0, 0.0, 1.0)));
}

TEST(TetrahedralMeshConstruction, StoresTetrahedra) {
  const ets::TetrahedralMesh mesh = build(validParts());

  EXPECT_THAT(mesh.tetrahedra(), ElementsAre(FieldsAre(ElementsAre(0U, 1U, 2U, 3U), 0U)));
}

TEST(TetrahedralMeshConstruction, StoresBoundaryTriangles) {
  const ets::TetrahedralMesh mesh = build(validParts());

  EXPECT_THAT(mesh.boundaryTriangles(), ElementsAre(FieldsAre(ElementsAre(0U, 1U, 2U), 1U)));
}

TEST(TetrahedralMeshConstruction, StoresRegions) {
  const ets::TetrahedralMesh mesh = build(validParts());

  EXPECT_THAT(mesh.regions(),
              ElementsAre(FieldsAre("copper", ets::RegionKind::Volume, Optional(1)),
                          FieldsAre("terminal", ets::RegionKind::Surface, Optional(2))));
}

TEST(TetrahedralMeshRegionLookup, FindsEachRegionByName) {
  constexpr ets::RegionIndex EXPECTED_COPPER_INDEX = 0;
  constexpr ets::RegionIndex EXPECTED_TERMINAL_INDEX = 1;
  const ets::TetrahedralMesh mesh = build(validParts());

  EXPECT_THAT(mesh.findRegion("copper"), Optional(EXPECTED_COPPER_INDEX));
  EXPECT_THAT(mesh.findRegion("terminal"), Optional(EXPECTED_TERMINAL_INDEX));
}

TEST(TetrahedralMeshRegionLookup, ReturnsNothingForAnUnknownOrDifferentlyCasedName) {
  const ets::TetrahedralMesh mesh = build(validParts());

  EXPECT_EQ(mesh.findRegion("air"), std::nullopt);
  EXPECT_EQ(mesh.findRegion("Copper"), std::nullopt);
}

TEST(TetrahedralMeshRejectedStructure, RejectsAMeshWithoutTetrahedra) {
  MeshParts parts = validParts();
  parts.tetrahedra.clear();

  expectRejected(std::move(parts), Reason::NoTetrahedra, Item::Mesh, 0, "mesh");
}

TEST(TetrahedralMeshRejectedStructure, RejectsATetrahedronNodeIndexOutOfRange) {
  constexpr ets::NodeIndex OUT_OF_RANGE_NODE = 4;
  MeshParts parts = validParts();
  parts.tetrahedra[0].nodes[3] = OUT_OF_RANGE_NODE;

  expectRejected(std::move(parts), Reason::NodeIndexOutOfRange, Item::Tetrahedron, 0,
                 "tetrahedron 0");
}

TEST(TetrahedralMeshRejectedStructure, RejectsATriangleNodeIndexOutOfRange) {
  constexpr ets::NodeIndex OUT_OF_RANGE_NODE = 7;
  MeshParts parts = validParts();
  parts.triangles[0].nodes[1] = OUT_OF_RANGE_NODE;

  expectRejected(std::move(parts), Reason::NodeIndexOutOfRange, Item::Triangle, 0, "triangle 0");
}

TEST(TetrahedralMeshRejectedStructure, RejectsATetrahedronRegionIndexOutOfRange) {
  constexpr ets::RegionIndex OUT_OF_RANGE_REGION = 2;
  MeshParts parts = validParts();
  parts.tetrahedra[0].region = OUT_OF_RANGE_REGION;

  expectRejected(std::move(parts), Reason::RegionIndexOutOfRange, Item::Tetrahedron, 0,
                 "tetrahedron 0");
}

TEST(TetrahedralMeshRejectedStructure, RejectsATriangleRegionIndexOutOfRange) {
  constexpr ets::RegionIndex OUT_OF_RANGE_REGION = 5;
  MeshParts parts = validParts();
  parts.triangles[0].region = OUT_OF_RANGE_REGION;

  expectRejected(std::move(parts), Reason::RegionIndexOutOfRange, Item::Triangle, 0, "triangle 0");
}

TEST(TetrahedralMeshRejectedStructure, RejectsATetrahedronInASurfaceRegion) {
  constexpr ets::RegionIndex SURFACE_REGION = 1;
  MeshParts parts = validParts();
  parts.tetrahedra[0].region = SURFACE_REGION;

  expectRejected(std::move(parts), Reason::RegionKindMismatch, Item::Tetrahedron, 0,
                 "tetrahedron 0");
}

TEST(TetrahedralMeshRejectedStructure, RejectsATriangleInAVolumeRegion) {
  constexpr ets::RegionIndex VOLUME_REGION = 0;
  MeshParts parts = validParts();
  parts.triangles[0].region = VOLUME_REGION;

  expectRejected(std::move(parts), Reason::RegionKindMismatch, Item::Triangle, 0, "triangle 0");
}

TEST(TetrahedralMeshRejectedRegions, RejectsAnEmptyRegionName) {
  MeshParts parts = validParts();
  parts.regions[1].name = "";

  expectRejected(std::move(parts), Reason::EmptyRegionName, Item::Region, 1, "region 1");
}

struct NameCase {
  std::string name;
  std::string text;
};

class TetrahedralMeshAcceptedRegionName : public ::testing::TestWithParam<NameCase> {};

TEST_P(TetrahedralMeshAcceptedRegionName, StoresTheName) {
  const NameCase &accepted = GetParam();
  MeshParts parts = validParts();
  parts.regions[1].name = accepted.text;

  const ets::TetrahedralMesh mesh = build(std::move(parts));

  EXPECT_EQ(mesh.regions()[1].name, accepted.text);
}

// Valid UTF-8 names without control characters, including the code points on
// each side of every rule (D-100).
INSTANTIATE_TEST_SUITE_P(TetrahedralMesh, TetrahedralMeshAcceptedRegionName,
                         ::testing::Values(NameCase{"Accented", "Kupfer \xC3\xA4"},
                                           NameCase{"NoBreakSpace", "\xC2\xA0"},
                                           NameCase{"Tilde", "~"},
                                           NameCase{"LargestTwoByte", "\xDF\xBF"},
                                           NameCase{"SmallestThreeByte", "\xE0\xA0\x80"},
                                           NameCase{"EuroSign", "\xE2\x82\xAC"},
                                           NameCase{"BelowSurrogates", "\xED\x9F\xBF"},
                                           NameCase{"AboveSurrogates", "\xEE\x80\x80"},
                                           NameCase{"LargestThreeByte", "\xEF\xBF\xBF"},
                                           NameCase{"SmallestFourByte", "\xF0\x90\x80\x80"},
                                           NameCase{"MiddleFourByte", "\xF1\x80\x80\x80"},
                                           NameCase{"LargestCodePoint", "\xF4\x8F\xBF\xBF"}),
                         [](const auto &paramInfo) { return paramInfo.param.name; });

// Expects a mesh whose region 1 has the given name to be rejected for the
// given reason, with the detail (such as "at byte 2") in the message. The
// lambda copies the parts, since GoogleTest calls it again to explain a failure.
void expectRegionNameRejected(const std::string &name, Reason expectedReason,
                              const std::string &expectedDetail) {
  MeshParts parts = validParts();
  parts.regions[1].name = name;

  EXPECT_THAT([&parts] { static_cast<void>(build(parts)); },
              ::testing::Throws<ets::MeshValidationError>(
                  AllOf(Property(&ets::MeshValidationError::reason, expectedReason),
                        Property(&ets::MeshValidationError::item, Item::Region),
                        Property(&ets::MeshValidationError::index, 1U),
                        Property(&ets::MeshValidationError::what, HasSubstr("region 1: name \"")),
                        Property(&ets::MeshValidationError::what, HasSubstr(expectedDetail)))));
}

struct BadNameCase {
  std::string name;
  std::string text;
  std::string expectedDetail;
};

class TetrahedralMeshInvalidUtf8RegionName : public ::testing::TestWithParam<BadNameCase> {};

TEST_P(TetrahedralMeshInvalidUtf8RegionName, RejectsTheNameNamingTheByte) {
  const BadNameCase &invalid = GetParam();

  expectRegionNameRejected(invalid.text, Reason::InvalidUtf8RegionName, invalid.expectedDetail);
}

INSTANTIATE_TEST_SUITE_P(
    TetrahedralMesh, TetrahedralMeshInvalidUtf8RegionName,
    ::testing::Values(
        BadNameCase{"LoneContinuationByte", "a\x80", "is not valid UTF-8 at byte 1"},
        BadNameCase{"ByteFF", "x\xFF", "is not valid UTF-8 at byte 1"},
        BadNameCase{"OverlongTwoByteFromC0", "\xC0\xAF", "is not valid UTF-8 at byte 0"},
        BadNameCase{"OverlongTwoByteFromC1", "\xC1\xBF", "is not valid UTF-8 at byte 0"},
        BadNameCase{"SecondByteBelowRange", "\xC3(", "is not valid UTF-8 at byte 0"},
        BadNameCase{"SecondByteAboveRange", "\xC3\xC0", "is not valid UTF-8 at byte 0"},
        BadNameCase{"TruncatedAtTheEnd", "ab\xC3", "is not valid UTF-8 at byte 2"},
        BadNameCase{"SecondOfThreeBytesBelowRange", "\xE2(\xAC", "is not valid UTF-8 at byte 0"},
        BadNameCase{"ThirdByteBelowRange",
                    "\xE2\x82"
                    "a",
                    "is not valid UTF-8 at byte 0"},
        BadNameCase{"ThirdByteAboveRange", "\xE2\x82\xC0", "is not valid UTF-8 at byte 0"},
        BadNameCase{"TruncatedThreeByte", "\xE2\x82", "is not valid UTF-8 at byte 0"},
        BadNameCase{"FourthByteBelowRange", "\xF0\x9F\x98(", "is not valid UTF-8 at byte 0"},
        BadNameCase{"TruncatedFourByte", "\xF0\x9F\x98", "is not valid UTF-8 at byte 0"},
        BadNameCase{"OverlongThreeByte", "\xE0\x9F\xBF", "is not valid UTF-8 at byte 0"},
        BadNameCase{"Surrogate", "\xED\xA0\x80", "is not valid UTF-8 at byte 0"},
        BadNameCase{"OverlongFourByte", "\xF0\x8F\xBF\xBF", "is not valid UTF-8 at byte 0"},
        BadNameCase{"AboveLargestCodePoint", "\xF4\x90\x80\x80", "is not valid UTF-8 at byte 0"},
        BadNameCase{"LeadByteF5", "\xF5\x80\x80\x80", "is not valid UTF-8 at byte 0"},
        BadNameCase{"LeadByteF7", "\xF7\xBF\xBF\xBF", "is not valid UTF-8 at byte 0"},
        BadNameCase{"AfterAControlCharacter", "\x01\xFF", "is not valid UTF-8 at byte 1"},
        BadNameCase{"AfterAValidTwoByteCharacter", "\xC3\xA4\xFF", "is not valid UTF-8 at byte 2"}),
    [](const auto &paramInfo) { return paramInfo.param.name; });

class TetrahedralMeshControlCharacterInRegionName : public ::testing::TestWithParam<BadNameCase> {};

TEST_P(TetrahedralMeshControlCharacterInRegionName, RejectsTheNameNamingTheCharacter) {
  const BadNameCase &invalid = GetParam();

  expectRegionNameRejected(invalid.text, Reason::ControlCharacterInRegionName,
                           invalid.expectedDetail);
}

INSTANTIATE_TEST_SUITE_P(
    TetrahedralMesh, TetrahedralMeshControlCharacterInRegionName,
    ::testing::Values(
        BadNameCase{"Null", std::string("a\0b", 3), "contains control character U+0000 at byte 1"},
        BadNameCase{"StartOfHeading", "\x01", "contains control character U+0001 at byte 0"},
        BadNameCase{"Tab", "a\tb", "contains control character U+0009 at byte 1"},
        BadNameCase{"LineFeed", "a\nb", "contains control character U+000A at byte 1"},
        BadNameCase{"UnitSeparator", "\x1F", "contains control character U+001F at byte 0"},
        BadNameCase{"Delete", "\x7F", "contains control character U+007F at byte 0"},
        BadNameCase{"FirstC1Control", "\xC2\x80", "contains control character U+0080 at byte 0"},
        BadNameCase{"LastC1Control", "\xC2\x9F", "contains control character U+009F at byte 0"},
        BadNameCase{"AfterAMultiByteCharacter", "\xC3\xA4\x01",
                    "contains control character U+0001 at byte 2"}),
    [](const auto &paramInfo) { return paramInfo.param.name; });

TEST(TetrahedralMeshRejectedRegions, QuotesTheNameWithUnprintableBytesEscaped) {
  MeshParts parts = validParts();
  parts.regions[1].name = "co\x01pp\xFF\xC2\x85r\xC3\xA4";

  EXPECT_THAT(
      [&parts] { static_cast<void>(build(parts)); },
      ::testing::Throws<ets::MeshValidationError>(Property(
          &ets::MeshValidationError::what, HasSubstr(R"(region 1: name "co\x01pp\xFF\xC2\x85r)"
                                                     "\xC3\xA4\""))));
}

TEST(TetrahedralMeshRejectedRegions, RejectsASurfaceRegionNamedLikeAVolumeRegion) {
  MeshParts parts = validParts();
  parts.regions[1].name = "copper";

  expectRejected(std::move(parts), Reason::DuplicateRegionName, Item::Region, 1, "region 1");
}

TEST(TetrahedralMeshRejectedRegions, RejectsAVolumeRegionWithoutTetrahedra) {
  MeshParts parts = validParts();
  parts.regions.push_back({.name = "air", .kind = ets::RegionKind::Volume, .gmshTag = 3});

  expectRejected(std::move(parts), Reason::EmptyRegion, Item::Region, 2, "region 2");
}

TEST(TetrahedralMeshRejectedRegions, RejectsASurfaceRegionWithoutTriangles) {
  MeshParts parts = validParts();
  parts.regions.push_back({.name = "ground", .kind = ets::RegionKind::Surface, .gmshTag = 3});

  expectRejected(std::move(parts), Reason::EmptyRegion, Item::Region, 2, "region 2");
}

struct NonFiniteCoordinateCase {
  std::string name;
  std::size_t node;
  ets::Vector3 position;
};

class TetrahedralMeshRejectedNonFiniteCoordinate
    : public ::testing::TestWithParam<NonFiniteCoordinateCase> {};

TEST_P(TetrahedralMeshRejectedNonFiniteCoordinate, RejectsTheNode) {
  const NonFiniteCoordinateCase &testCase = GetParam();
  MeshParts parts = validParts();
  parts.nodes[testCase.node] = testCase.position;

  expectRejected(std::move(parts), Reason::NonFiniteCoordinate, Item::Node, testCase.node,
                 "node " + std::to_string(testCase.node));
}

constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();
constexpr double INFINITY_VALUE = std::numeric_limits<double>::infinity();

INSTANTIATE_TEST_SUITE_P(
    TetrahedralMesh, TetrahedralMeshRejectedNonFiniteCoordinate,
    ::testing::Values(NonFiniteCoordinateCase{"NotANumberX", 2, {NOT_A_NUMBER, 1.0, 0.0}},
                      NonFiniteCoordinateCase{"InfinityY", 1, {1.0, INFINITY_VALUE, 0.0}},
                      NonFiniteCoordinateCase{"NegativeInfinityZ", 3, {0.0, 0.0, -INFINITY_VALUE}}),
    [](const auto &paramInfo) { return paramInfo.param.name; });

TEST(TetrahedralMeshRejectedNodes, RejectsANodeUsedByNoTetrahedron) {
  MeshParts parts = validParts();
  parts.nodes.push_back({2.0, 2.0, 2.0});

  expectRejected(std::move(parts), Reason::UnusedNode, Item::Node, 4, "node 4");
}

TEST(TetrahedralMeshAcceptedTriangles, AcceptsEveryFaceInAnyNodeOrder) {
  constexpr std::size_t EXPECTED_TRIANGLE_COUNT = 4;
  MeshParts parts = validParts();
  parts.triangles = {{.nodes = {2, 0, 1}, .region = 1},
                     {.nodes = {3, 1, 0}, .region = 1},
                     {.nodes = {1, 2, 3}, .region = 1},
                     {.nodes = {0, 3, 2}, .region = 1}};

  const ets::TetrahedralMesh mesh = build(std::move(parts));

  EXPECT_EQ(mesh.boundaryTriangles().size(), EXPECTED_TRIANGLE_COUNT);
}

TEST(TetrahedralMeshAcceptedTriangles, AcceptsAFaceOfTheSecondTetrahedron) {
  constexpr std::size_t EXPECTED_TRIANGLE_COUNT = 1;
  MeshParts parts = twoTetrahedronParts();
  parts.triangles = {{.nodes = {4, 2, 1}, .region = 1}};

  const ets::TetrahedralMesh mesh = build(std::move(parts));

  EXPECT_EQ(mesh.boundaryTriangles().size(), EXPECTED_TRIANGLE_COUNT);
}

TEST(TetrahedralMeshAcceptedTriangles, AcceptsAFaceWhoseFirstNodeAlsoBelongsToAnotherTetrahedron) {
  // Node 1 belongs to both tetrahedra; only the second has the face (1, 4, 2).
  constexpr std::size_t EXPECTED_TRIANGLE_COUNT = 1;
  MeshParts parts = twoTetrahedronParts();
  parts.triangles = {{.nodes = {1, 4, 2}, .region = 1}};

  const ets::TetrahedralMesh mesh = build(std::move(parts));

  EXPECT_EQ(mesh.boundaryTriangles().size(), EXPECTED_TRIANGLE_COUNT);
}

TEST(TetrahedralMeshRejectedTriangles, RejectsATriangleThatIsNoTetrahedronFace) {
  MeshParts parts = twoTetrahedronParts();
  parts.triangles.push_back({.nodes = {0, 1, 4}, .region = 1});

  expectRejected(std::move(parts), Reason::TriangleNotOnTetrahedronFace, Item::Triangle, 1,
                 "triangle 1");
}

TEST(TetrahedralMeshRejectedGeometry, RejectsAnInvertedTetrahedron) {
  MeshParts parts = validParts();
  parts.tetrahedra[0].nodes = {0, 2, 1, 3};

  expectRejected(std::move(parts), Reason::InvertedTetrahedron, Item::Tetrahedron, 0,
                 "tetrahedron 0");
}

TEST(TetrahedralMeshRejectedGeometry, RejectsAnInvertedSecondTetrahedron) {
  MeshParts parts = twoTetrahedronParts();
  parts.tetrahedra[1].nodes = {2, 1, 3, 4};

  expectRejected(std::move(parts), Reason::InvertedTetrahedron, Item::Tetrahedron, 1,
                 "tetrahedron 1");
}

TEST(TetrahedralMeshRejectedGeometry, RejectsAZeroVolumeTetrahedronAsDegenerateNotInverted) {
  MeshParts parts = validParts();
  parts.nodes[3] = {0.5, 0.5, 0.0};

  expectRejected(std::move(parts), Reason::DegenerateTetrahedron, Item::Tetrahedron, 0,
                 "tetrahedron 0");
}

// A unit right triangle in z = 0 with the apex at (0.3, 0.3, height). Its
// quality q = V / L_rms^3 is about 0.1985 * height for small heights.
MeshParts flatteningParts(double apexHeight) {
  MeshParts parts = validParts();
  parts.nodes[3] = {0.3, 0.3, apexHeight};
  return parts;
}

TEST(TetrahedralMeshAcceptedGeometry, AcceptsQualityJustAboveTheThreshold) {
  // Height 5.3e-8 m gives q = 1.052e-8, 5% above the 1e-8 threshold (D-68). The
  // margin is tight so that an error of more than about 5% in q is caught.
  constexpr double APEX_HEIGHT = 5.3e-8;
  constexpr std::size_t EXPECTED_TETRAHEDRON_COUNT = 1;

  const ets::TetrahedralMesh mesh = build(flatteningParts(APEX_HEIGHT));

  EXPECT_EQ(mesh.tetrahedra().size(), EXPECTED_TETRAHEDRON_COUNT);
}

TEST(TetrahedralMeshRejectedGeometry, RejectsQualityJustBelowTheThreshold) {
  // Height 4.7e-8 m gives q = 9.33e-9, 7% below the 1e-8 threshold (D-68).
  constexpr double APEX_HEIGHT = 4.7e-8;

  expectRejected(flatteningParts(APEX_HEIGHT), Reason::DegenerateTetrahedron, Item::Tetrahedron, 0,
                 "tetrahedron 0");
}

TEST(TetrahedralMeshAcceptedGeometry, AcceptsATinyWellShapedTetrahedron) {
  // Edges of 10 um: volume 1.67e-16 m^3, which a size cutoff would reject, but
  // quality 0.0907, the same as at any scale (D-68).
  constexpr double EDGE = 1e-5;
  constexpr std::size_t EXPECTED_TETRAHEDRON_COUNT = 1;
  MeshParts parts = validParts();
  parts.nodes = {{0.0, 0.0, 0.0}, {EDGE, 0.0, 0.0}, {0.0, EDGE, 0.0}, {0.0, 0.0, EDGE}};

  const ets::TetrahedralMesh mesh = build(std::move(parts));

  EXPECT_EQ(mesh.tetrahedra().size(), EXPECTED_TETRAHEDRON_COUNT);
}

TEST(TetrahedralMeshRejectedGeometry, RejectsALargeFlatTetrahedron) {
  // Height 1e-9 m: volume 1.67e-10 m^3, a million times the tiny tetrahedron
  // above, but quality 1.985e-10 (D-68).
  constexpr double APEX_HEIGHT = 1e-9;

  expectRejected(flatteningParts(APEX_HEIGHT), Reason::DegenerateTetrahedron, Item::Tetrahedron, 0,
                 "tetrahedron 0");
}

TEST(TetrahedralMeshCheckOrder, ReportsATriangleNodeIndexBeforeATetrahedronRegionKind) {
  // Every node and region index is checked (checks 2 and 3) before any region
  // kind (check 4), so later checks never read through a bad index.
  constexpr ets::RegionIndex SURFACE_REGION = 1;
  constexpr ets::NodeIndex OUT_OF_RANGE_NODE = 9;
  MeshParts parts = validParts();
  parts.tetrahedra[0].region = SURFACE_REGION;
  parts.triangles[0].nodes[2] = OUT_OF_RANGE_NODE;

  expectRejected(std::move(parts), Reason::NodeIndexOutOfRange, Item::Triangle, 0, "triangle 0");
}

TEST(TetrahedralMeshCheckOrder, ReportsARegionNameProblemBeforeGeometry) {
  MeshParts parts = validParts();
  parts.tetrahedra[0].nodes = {0, 2, 1, 3};
  parts.regions[0].name = "";

  expectRejected(std::move(parts), Reason::EmptyRegionName, Item::Region, 0, "region 0");
}

TEST(TetrahedralMeshCheckOrder, ReportsAnEmptyNameBeforeInvalidUtf8) {
  MeshParts parts = validParts();
  parts.regions[0].name = "\xFF";
  parts.regions[1].name = "";

  expectRejected(std::move(parts), Reason::EmptyRegionName, Item::Region, 1, "region 1");
}

TEST(TetrahedralMeshCheckOrder, ReportsInvalidUtf8BeforeAControlCharacter) {
  MeshParts parts = validParts();
  parts.regions[0].name = "cop\tper";
  parts.regions[1].name = "\xFF";

  expectRejected(parts, Reason::InvalidUtf8RegionName, Item::Region, 1, "region 1");
}

TEST(TetrahedralMeshCheckOrder, ReportsAControlCharacterBeforeADuplicateName) {
  MeshParts parts = validParts();
  parts.regions[0].name = "cop\tper";
  parts.regions[1].name = "cop\tper";

  expectRejected(parts, Reason::ControlCharacterInRegionName, Item::Region, 0, "region 0");
}

} // namespace
