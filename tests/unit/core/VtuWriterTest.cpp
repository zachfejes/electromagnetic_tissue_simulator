#include "ets/core/VtuWriter.hpp"

#include "ScratchDirectory.hpp"
#include "TestFixtures.hpp"
#include "VtuTestReader.hpp"
#include "ets/core/FieldLocation.hpp"
#include "ets/core/FileError.hpp"
#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/VtuEncoding.hpp"
#include "ets/core/VtuField.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace {

using ::testing::AllOf;
using ::testing::Contains;
using ::testing::ElementsAre;
using ::testing::EndsWith;
using ::testing::HasSubstr;
using ::testing::IsSupersetOf;
using ::testing::Not;
using ::testing::Pair;
using ::testing::ThrowsMessage;

// Two tetrahedra in two volume regions, with a surface region between them in
// the region list, so the file's volume-only numbering (D-103) differs from the mesh's:
// region 0 "copper" (volume), 1 "terminal" (surface), 2 "air" (volume).
ets::TetrahedralMesh twoRegionMesh() {
  return {{{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}, {1.0, 1.0, 1.0}},
          {{{0, 1, 2, 3}, 0}, {{1, 2, 3, 4}, 2}},
          {{{0, 1, 2}, 1}},
          {{"copper", ets::RegionKind::Volume, std::nullopt},
           {"terminal", ets::RegionKind::Surface, std::nullopt},
           {"air", ets::RegionKind::Volume, std::nullopt}}};
}

const std::vector<ets::VtuField> NO_FIELDS;

// Writes the mesh and fields to a scratch file in the encoding and reads the file back.
ets::test::VtuFile writeAndRead(const ets::TetrahedralMesh &mesh,
                                std::span<const ets::VtuField> fields, ets::VtuEncoding encoding) {
  const ets::test::ScratchDirectory scratch;
  const std::filesystem::path path = scratch.path() / "mesh.vtu";
  ets::writeVtu(path, mesh, fields, encoding);
  return ets::test::readVtuFile(path);
}

// The format attribute of every data array in a file of the encoding (D-114).
std::string formatFor(ets::VtuEncoding encoding) {
  return encoding == ets::VtuEncoding::Ascii ? "ascii" : "appended";
}

// Test suites whose tests run once per encoding: what they check holds for both.
class VtuWriterMesh : public ::testing::TestWithParam<ets::VtuEncoding> {};
class VtuWriterRegions : public ::testing::TestWithParam<ets::VtuEncoding> {};
class VtuWriterFields : public ::testing::TestWithParam<ets::VtuEncoding> {};
class VtuWriterNumbers : public ::testing::TestWithParam<ets::VtuEncoding> {};
class VtuWriterFile : public ::testing::TestWithParam<ets::VtuEncoding> {};

const auto BOTH_ENCODINGS = ::testing::Values(ets::VtuEncoding::Ascii, ets::VtuEncoding::Binary);
const auto ENCODING_NAME = [](const auto &paramInfo) {
  return paramInfo.param == ets::VtuEncoding::Ascii ? "Ascii" : "Binary";
};
INSTANTIATE_TEST_SUITE_P(VtuWriter, VtuWriterMesh, BOTH_ENCODINGS, ENCODING_NAME);
INSTANTIATE_TEST_SUITE_P(VtuWriter, VtuWriterRegions, BOTH_ENCODINGS, ENCODING_NAME);
INSTANTIATE_TEST_SUITE_P(VtuWriter, VtuWriterFields, BOTH_ENCODINGS, ENCODING_NAME);
INSTANTIATE_TEST_SUITE_P(VtuWriter, VtuWriterNumbers, BOTH_ENCODINGS, ENCODING_NAME);
INSTANTIATE_TEST_SUITE_P(VtuWriter, VtuWriterFile, BOTH_ENCODINGS, ENCODING_NAME);

TEST_P(VtuWriterMesh, WritesEveryNodeAsAPointInNodeOrder) {
  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), NO_FIELDS, GetParam());

  ASSERT_EQ(file.points.size(), 1U);
  EXPECT_THAT(file.points[0].attributes,
              IsSupersetOf({Pair("type", "Float64"), Pair("NumberOfComponents", "3")}));
  EXPECT_THAT(file.points[0].attributes, Contains(Pair("format", formatFor(GetParam()))));
  EXPECT_THAT(
      ets::test::doublesOf(file.points[0]),
      ElementsAre(0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0));
}

TEST_P(VtuWriterMesh, WritesEachTetrahedronsNodesAsItsConnectivity) {
  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), NO_FIELDS, GetParam());

  const ets::test::VtuArray &connectivity = ets::test::arrayNamed(file.cells, "connectivity");
  EXPECT_THAT(connectivity.attributes, Contains(Pair("type", "Int64")));
  EXPECT_THAT(connectivity.attributes, Contains(Pair("format", formatFor(GetParam()))));
  EXPECT_THAT(ets::test::integersOf(connectivity), ElementsAre(0, 1, 2, 3, 1, 2, 3, 4));
}

TEST_P(VtuWriterMesh, WritesTheEndOfEachTetrahedronsConnectivityAsItsOffset) {
  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), NO_FIELDS, GetParam());

  const ets::test::VtuArray &offsets = ets::test::arrayNamed(file.cells, "offsets");
  EXPECT_THAT(offsets.attributes, Contains(Pair("type", "Int64")));
  EXPECT_THAT(offsets.attributes, Contains(Pair("format", formatFor(GetParam()))));
  EXPECT_THAT(ets::test::integersOf(offsets), ElementsAre(4, 8));
}

TEST_P(VtuWriterMesh, WritesEveryCellAsAVtkTetrahedron) {
  constexpr std::int64_t VTK_TETRA = 10;

  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), NO_FIELDS, GetParam());

  const ets::test::VtuArray &types = ets::test::arrayNamed(file.cells, "types");
  EXPECT_THAT(types.attributes, Contains(Pair("type", "UInt8")));
  EXPECT_THAT(types.attributes, Contains(Pair("format", formatFor(GetParam()))));
  EXPECT_THAT(ets::test::integersOf(types), ElementsAre(VTK_TETRA, VTK_TETRA));
}

TEST_P(VtuWriterMesh, DeclaresTheNumberOfPointsAndCells) {
  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), NO_FIELDS, GetParam());

  EXPECT_THAT(file.pieceAttributes,
              ElementsAre(Pair("NumberOfCells", "2"), Pair("NumberOfPoints", "5")));
}

TEST_P(VtuWriterMesh, DeclaresAVersion1UnstructuredGridWith64BitHeaders) {
  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), NO_FIELDS, GetParam());

  EXPECT_THAT(file.fileAttributes,
              ElementsAre(Pair("byte_order", "LittleEndian"), Pair("header_type", "UInt64"),
                          Pair("type", "UnstructuredGrid"), Pair("version", "1.0")));
}

TEST_P(VtuWriterRegions, NumbersEachCellsRegionAmongTheVolumeRegionsOnly) {
  // Mesh regions copper (0), terminal (1, a surface), air (2): air is the second volume.
  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), NO_FIELDS, GetParam());

  const ets::test::VtuArray &region = ets::test::arrayNamed(file.cellData, "region");
  EXPECT_THAT(region.attributes, Contains(Pair("type", "UInt32")));
  EXPECT_THAT(region.attributes, Contains(Pair("format", formatFor(GetParam()))));
  EXPECT_THAT(ets::test::integersOf(region), ElementsAre(0, 1));
}

TEST_P(VtuWriterRegions, StoresTheVolumeRegionNamesInTheirNumberOrder) {
  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), NO_FIELDS, GetParam());

  const ets::test::VtuArray &names = ets::test::arrayNamed(file.fieldData, "region_names");
  EXPECT_THAT(names.attributes,
              IsSupersetOf({Pair("type", "String"), Pair("NumberOfTuples", "2")}));
  EXPECT_THAT(names.attributes, Contains(Pair("format", formatFor(GetParam()))));
  EXPECT_THAT(ets::test::stringsOf(names), ElementsAre("copper", "air"));
}

TEST_P(VtuWriterRegions, StoresMultiByteUtf8NamesByteForByte) {
  // "Kupfer" with u-umlaut (C3 BC) and "Luft" with a euro sign (E2 82 AC): bytes above 127.
  const ets::TetrahedralMesh mesh{
      {{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}, {1.0, 1.0, 1.0}},
      {{{0, 1, 2, 3}, 0}, {{1, 2, 3, 4}, 1}},
      {},
      {{"K\xC3\xBCpfer", ets::RegionKind::Volume, std::nullopt},
       {"Luft\xE2\x82\xAC", ets::RegionKind::Volume, std::nullopt}}};

  const ets::test::VtuFile file = writeAndRead(mesh, NO_FIELDS, GetParam());

  EXPECT_THAT(ets::test::stringsOf(ets::test::arrayNamed(file.fieldData, "region_names")),
              ElementsAre("K\xC3\xBCpfer", "Luft\xE2\x82\xAC"));
}

TEST_P(VtuWriterFields, WritesAPointScalarFieldAsPointData) {
  const std::vector<ets::VtuField> fields{
      {"potential", ets::FieldLocation::Point, 1, {0.0, 1.5, -2.0, 4.0, 8.0}}};

  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), fields, GetParam());

  const ets::test::VtuArray &potential = ets::test::arrayNamed(file.pointData, "potential");
  EXPECT_THAT(potential.attributes, Contains(Pair("type", "Float64")));
  EXPECT_THAT(potential.attributes, Contains(Pair("format", formatFor(GetParam()))));
  EXPECT_THAT(ets::test::doublesOf(potential), ElementsAre(0.0, 1.5, -2.0, 4.0, 8.0));
}

TEST_P(VtuWriterFields, WritesACellScalarFieldAsCellData) {
  const std::vector<ets::VtuField> fields{
      {"conductivity", ets::FieldLocation::Cell, 1, {5.8e7, 0.0}}};

  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), fields, GetParam());

  EXPECT_THAT(ets::test::namesOf(file.pointData), ::testing::IsEmpty());
  const ets::test::VtuArray &conductivity = ets::test::arrayNamed(file.cellData, "conductivity");
  EXPECT_THAT(conductivity.attributes, Contains(Pair("type", "Float64")));
  EXPECT_THAT(conductivity.attributes, Contains(Pair("format", formatFor(GetParam()))));
  EXPECT_THAT(ets::test::doublesOf(conductivity), ElementsAre(5.8e7, 0.0));
}

TEST_P(VtuWriterFields, DeclaresAVectorFieldsThreeComponents) {
  const std::vector<ets::VtuField> fields{
      {"current_density", ets::FieldLocation::Cell, 3, {1.0, 2.0, 3.0, -4.0, -5.0, -6.0}}};

  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), fields, GetParam());

  const ets::test::VtuArray &current = ets::test::arrayNamed(file.cellData, "current_density");
  EXPECT_THAT(current.attributes, Contains(Pair("NumberOfComponents", "3")));
  EXPECT_THAT(current.attributes, Contains(Pair("format", formatFor(GetParam()))));
  EXPECT_THAT(ets::test::doublesOf(current), ElementsAre(1.0, 2.0, 3.0, -4.0, -5.0, -6.0));
}

TEST_P(VtuWriterFields, DeclaresATensorFieldsNineComponents) {
  // Row by row, as ParaView reads a 9-component array as a 3×3 tensor.
  const std::vector<ets::VtuField> fields{{"conductivity_tensor",
                                           ets::FieldLocation::Cell,
                                           9,
                                           {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, -1.0, -2.0,
                                            -3.0, -4.0, -5.0, -6.0, -7.0, -8.0, -9.0}}};

  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), fields, GetParam());

  const ets::test::VtuArray &tensor = ets::test::arrayNamed(file.cellData, "conductivity_tensor");
  EXPECT_THAT(tensor.attributes, Contains(Pair("NumberOfComponents", "9")));
  EXPECT_THAT(tensor.attributes, Contains(Pair("format", formatFor(GetParam()))));
  EXPECT_THAT(ets::test::doublesOf(tensor),
              ElementsAre(1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, -1.0, -2.0, -3.0, -4.0, -5.0,
                          -6.0, -7.0, -8.0, -9.0));
}

TEST_P(VtuWriterNumbers, WritesFieldValuesThatReadBackExactly) {
  // Values whose shortest exact text needs many digits, or is easy to get wrong.
  const std::vector<double> values{0.1,
                                   1.0 / 3.0,
                                   -0.0,
                                   std::numeric_limits<double>::denorm_min(),
                                   std::numeric_limits<double>::min(),
                                   std::numeric_limits<double>::max(),
                                   std::numeric_limits<double>::lowest(),
                                   123456789.12345679,
                                   -2.5e-300,
                                   6.02214076e23,
                                   0.3,
                                   -1.0 / 7.0,
                                   1e-5,
                                   9007199254740992.0,
                                   2.0 / 3.0};
  const std::vector<ets::VtuField> fields{{"awkward", ets::FieldLocation::Point, 3, values}};
  const std::vector<std::uint64_t> expectedBits =
      ets::test::bitsOf({0.1, 1.0 / 3.0, -0.0, std::numeric_limits<double>::denorm_min(),
                         std::numeric_limits<double>::min(), std::numeric_limits<double>::max(),
                         std::numeric_limits<double>::lowest(), 123456789.12345679, -2.5e-300,
                         6.02214076e23, 0.3, -1.0 / 7.0, 1e-5, 9007199254740992.0, 2.0 / 3.0});

  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), fields, GetParam());

  EXPECT_EQ(
      ets::test::bitsOf(ets::test::doublesOf(ets::test::arrayNamed(file.pointData, "awkward"))),
      expectedBits);
}

TEST_P(VtuWriterNumbers, WritesCoordinatesThatReadBackExactly) {
  // The two-region mesh scaled by 1/3 and moved by (0.1, -0.7, 1e-9): no coordinate is short.
  constexpr double THIRD = 1.0 / 3.0;
  constexpr double X = 0.1;
  constexpr double Y = -0.7;
  constexpr double Z = 1e-9;
  const ets::TetrahedralMesh mesh{{{X, Y, Z},
                                   {X + THIRD, Y, Z},
                                   {X, Y + THIRD, Z},
                                   {X, Y, Z + THIRD},
                                   {X + THIRD, Y + THIRD, Z + THIRD}},
                                  {{{0, 1, 2, 3}, 0}, {{1, 2, 3, 4}, 0}},
                                  {},
                                  {{"copper", ets::RegionKind::Volume, std::nullopt}}};
  const std::vector<std::uint64_t> expectedBits = ets::test::bitsOf(
      {0.1, -0.7, 1e-9, 0.1 + (1.0 / 3.0), -0.7, 1e-9, 0.1, -0.7 + (1.0 / 3.0), 1e-9, 0.1, -0.7,
       1e-9 + (1.0 / 3.0), 0.1 + (1.0 / 3.0), -0.7 + (1.0 / 3.0), 1e-9 + (1.0 / 3.0)});

  const ets::test::VtuFile file = writeAndRead(mesh, NO_FIELDS, GetParam());

  ASSERT_EQ(file.points.size(), 1U);
  EXPECT_EQ(ets::test::bitsOf(ets::test::doublesOf(file.points[0])), expectedBits);
}

TEST_P(VtuWriterFields, EscapesXmlSpecialCharactersInFieldNames) {
  const std::vector<ets::VtuField> fields{
      {R"(E & "B" <'re'>)", ets::FieldLocation::Cell, 1, {1.0, 2.0}}};

  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), fields, GetParam());

  EXPECT_THAT(ets::test::namesOf(file.cellData), ElementsAre("region", R"(E & "B" <'re'>)"));
}

TEST_P(VtuWriterFields, WritesEachXmlSpecialCharacterAsItsEntity) {
  const ets::test::ScratchDirectory scratch;
  const std::filesystem::path path = scratch.path() / "mesh.vtu";
  const std::vector<ets::VtuField> fields{
      {R"(E & "B" <'re'>)", ets::FieldLocation::Cell, 1, {1.0, 2.0}}};

  ets::writeVtu(path, twoRegionMesh(), fields, GetParam());

  EXPECT_THAT(ets::test::fileContents(path),
              HasSubstr("Name=\"E &amp; &quot;B&quot; &lt;&apos;re&apos;&gt;\""));
}

struct BadPathCase {
  std::string name;
  std::string fileName;
};

class VtuWriterRejectedPath : public ::testing::TestWithParam<BadPathCase> {};

TEST_P(VtuWriterRejectedPath, ThrowsInvalidArgumentErrorNamingThePath) {
  const ets::test::ScratchDirectory scratch;
  const std::filesystem::path path = scratch.path() / GetParam().fileName;

  EXPECT_THAT([&] { ets::writeVtu(path, twoRegionMesh(), NO_FIELDS); },
              ThrowsMessage<ets::InvalidArgumentError>(
                  HasSubstr("path \"" + path.string() + "\": must end in \".vtu\"")));
}

INSTANTIATE_TEST_SUITE_P(VtuWriter, VtuWriterRejectedPath,
                         ::testing::Values(BadPathCase{"OtherExtension", "mesh.txt"},
                                           BadPathCase{"UpperCaseExtension", "mesh.VTU"},
                                           BadPathCase{"MixedCaseExtension", "mesh.Vtu"},
                                           BadPathCase{"NoExtension", "mesh"},
                                           BadPathCase{"VtuBeforeAnotherExtension",
                                                       "mesh.vtu.bak"}),
                         [](const auto &paramInfo) { return paramInfo.param.name; });

TEST(VtuWriterAcceptedPath, AcceptsAVtuPathWithOtherDotsInItsName) {
  const ets::test::ScratchDirectory scratch;
  const std::filesystem::path path = scratch.path() / "results.v1.2.vtu";

  ets::writeVtu(path, twoRegionMesh(), NO_FIELDS);

  EXPECT_TRUE(std::filesystem::exists(path));
}

// A valid field to put ahead of the field under test, so messages must name the right index.
const ets::VtuField VALID_POINT_FIELD{
    "potential", ets::FieldLocation::Point, 1, {0.0, 1.0, 2.0, 3.0, 4.0}};

// Expects writeVtu to reject the fields with InvalidArgumentError whose message contains the text.
void expectFieldsRejected(const std::vector<ets::VtuField> &fields, const std::string &text) {
  const ets::test::ScratchDirectory scratch;
  const std::filesystem::path path = scratch.path() / "mesh.vtu";

  EXPECT_THAT([&] { ets::writeVtu(path, twoRegionMesh(), fields); },
              ThrowsMessage<ets::InvalidArgumentError>(HasSubstr(text)));
}

struct BadComponentsCase {
  std::string name;
  int components;
};

class VtuWriterRejectedComponents : public ::testing::TestWithParam<BadComponentsCase> {};

TEST_P(VtuWriterRejectedComponents, ThrowsInvalidArgumentErrorNamingTheField) {
  const ets::VtuField field{"field", ets::FieldLocation::Cell, GetParam().components, {}};

  expectFieldsRejected({VALID_POINT_FIELD, field}, "fields[1].components: must be 1, 3 or 9");
}

INSTANTIATE_TEST_SUITE_P(
    VtuWriter, VtuWriterRejectedComponents,
    ::testing::Values(BadComponentsCase{"Zero", 0}, BadComponentsCase{"Two", 2},
                      BadComponentsCase{"Four", 4}, BadComponentsCase{"Eight", 8},
                      BadComponentsCase{"Ten", 10}, BadComponentsCase{"Negative", -1}),
    [](const auto &paramInfo) { return paramInfo.param.name; });

struct BadValueCountCase {
  std::string name;
  ets::FieldLocation location;
  int components;
  std::size_t valueCount;
  std::string problem;
};

class VtuWriterRejectedValueCount : public ::testing::TestWithParam<BadValueCountCase> {};

TEST_P(VtuWriterRejectedValueCount, ThrowsInvalidArgumentErrorNamingTheField) {
  const BadValueCountCase &testCase = GetParam();
  const ets::VtuField field{"field", testCase.location, testCase.components,
                            std::vector<double>(testCase.valueCount, 1.0)};

  expectFieldsRejected({VALID_POINT_FIELD, field}, "fields[1].values: " + testCase.problem);
}

// The mesh has 5 nodes and 2 tetrahedra.
INSTANTIATE_TEST_SUITE_P(
    VtuWriter, VtuWriterRejectedValueCount,
    ::testing::Values(
        BadValueCountCase{"PointScalarWithOneValuePerCell", ets::FieldLocation::Point, 1, 2,
                          "has 2 values, but 5 nodes with 1 component need 5"},
        BadValueCountCase{"CellScalarWithOneValuePerNode", ets::FieldLocation::Cell, 1, 5,
                          "has 5 values, but 2 tetrahedra with 1 component need 2"},
        BadValueCountCase{"PointVectorWithOneValuePerNode", ets::FieldLocation::Point, 3, 5,
                          "has 5 values, but 5 nodes with 3 components need 15"},
        BadValueCountCase{"CellVectorWithOneValueTooMany", ets::FieldLocation::Cell, 3, 7,
                          "has 7 values, but 2 tetrahedra with 3 components need 6"},
        BadValueCountCase{"NoValues", ets::FieldLocation::Point, 1, 0,
                          "has 0 values, but 5 nodes with 1 component need 5"}),
    [](const auto &paramInfo) { return paramInfo.param.name; });

TEST(VtuWriterRejectedName, ThrowsInvalidArgumentErrorForAnEmptyName) {
  const ets::VtuField field{"", ets::FieldLocation::Cell, 1, {1.0, 2.0}};

  expectFieldsRejected({VALID_POINT_FIELD, field}, "fields[1].name: must not be empty");
}

struct BadNameTextCase {
  std::string name;
  std::string fieldName;
  std::string problem;
};

class VtuWriterRejectedNameText : public ::testing::TestWithParam<BadNameTextCase> {};

TEST_P(VtuWriterRejectedNameText, ThrowsInvalidArgumentErrorQuotingTheEscapedName) {
  const ets::VtuField field{GetParam().fieldName, ets::FieldLocation::Cell, 1, {1.0, 2.0}};

  expectFieldsRejected({VALID_POINT_FIELD, field}, "fields[1].name: " + GetParam().problem);
}

INSTANTIATE_TEST_SUITE_P(
    VtuWriter, VtuWriterRejectedNameText,
    ::testing::Values(
        BadNameTextCase{"InvalidUtf8", "phi\xFF", R"("phi\xFF" is not valid UTF-8 at byte 3)"},
        BadNameTextCase{"Tab", "phi\t", R"("phi\x09" contains control character U+0009 at byte 3)"},
        BadNameTextCase{"C1Control", "phi\xC2\x85",
                        R"("phi\xC2\x85" contains control character U+0085 at byte 3)"}),
    [](const auto &paramInfo) { return paramInfo.param.name; });

TEST(VtuWriterRejectedName, ThrowsInvalidArgumentErrorForTheReservedNameRegion) {
  const ets::VtuField field{"region", ets::FieldLocation::Point, 1, {0.0, 1.0, 2.0, 3.0, 4.0}};

  expectFieldsRejected({VALID_POINT_FIELD, field},
                       R"(fields[1].name: "region" is reserved for the region index array)");
}

struct DuplicateNameCase {
  std::string name;
  ets::FieldLocation secondLocation;
};

class VtuWriterRejectedDuplicateName : public ::testing::TestWithParam<DuplicateNameCase> {};

TEST_P(VtuWriterRejectedDuplicateName, ThrowsInvalidArgumentErrorNamingBothFields) {
  const ets::VtuField first{"temperature", ets::FieldLocation::Point, 1, {0.0, 1.0, 2.0, 3.0, 4.0}};
  const ets::VtuField second{"temperature", GetParam().secondLocation, 1,
                             GetParam().secondLocation == ets::FieldLocation::Point
                                 ? std::vector<double>{0.0, 1.0, 2.0, 3.0, 4.0}
                                 : std::vector<double>{0.0, 1.0}};

  expectFieldsRejected({VALID_POINT_FIELD, first, second},
                       R"(fields[2].name: "temperature" is already used by fields[1])");
}

INSTANTIATE_TEST_SUITE_P(
    VtuWriter, VtuWriterRejectedDuplicateName,
    ::testing::Values(DuplicateNameCase{"SameLocation", ets::FieldLocation::Point},
                      DuplicateNameCase{"OtherLocation", ets::FieldLocation::Cell}),
    [](const auto &paramInfo) { return paramInfo.param.name; });

struct NonFiniteValueCase {
  std::string name;
  double value;
  std::string text;
};

class VtuWriterRejectedValue : public ::testing::TestWithParam<NonFiniteValueCase> {};

TEST_P(VtuWriterRejectedValue, ThrowsInvalidArgumentErrorNamingTheFieldAndIndex) {
  const ets::VtuField field{
      "current_density", ets::FieldLocation::Cell, 3, {1.0, 2.0, 3.0, 4.0, GetParam().value, 6.0}};

  expectFieldsRejected({VALID_POINT_FIELD, field},
                       "fields[1].values[4]: must be finite, not " + GetParam().text);
}

INSTANTIATE_TEST_SUITE_P(
    VtuWriter, VtuWriterRejectedValue,
    ::testing::Values(
        NonFiniteValueCase{"NotANumber", std::numeric_limits<double>::quiet_NaN(), "nan"},
        NonFiniteValueCase{"PositiveInfinity", std::numeric_limits<double>::infinity(), "inf"},
        NonFiniteValueCase{"NegativeInfinity", -std::numeric_limits<double>::infinity(), "-inf"}),
    [](const auto &paramInfo) { return paramInfo.param.name; });

struct CheckOrderCase {
  std::string name;
  std::vector<ets::VtuField> fields;
  std::string reported;
};

class VtuWriterCheckOrder : public ::testing::TestWithParam<CheckOrderCase> {};

TEST_P(VtuWriterCheckOrder, ReportsTheFirstProblemInCheckOrder) {
  expectFieldsRejected(GetParam().fields, GetParam().reported);
}

INSTANTIATE_TEST_SUITE_P(
    VtuWriter, VtuWriterCheckOrder,
    ::testing::Values(CheckOrderCase{"EarlierFieldFirst",
                                     {{"potential", ets::FieldLocation::Point, 1, {1.0}},
                                      {"", ets::FieldLocation::Cell, 1, {1.0, 2.0}}},
                                     "fields[0].values: has 1 values"},
                      CheckOrderCase{"NameBeforeComponents",
                                     {{"", ets::FieldLocation::Cell, 2, {1.0, 2.0, 3.0, 4.0}}},
                                     "fields[0].name: must not be empty"},
                      CheckOrderCase{"ComponentsBeforeValueCount",
                                     {{"potential", ets::FieldLocation::Cell, 2, {1.0, 2.0}}},
                                     "fields[0].components: must be 1, 3 or 9, not 2"},
                      CheckOrderCase{"ValueCountBeforeValues",
                                     {{"potential",
                                       ets::FieldLocation::Cell,
                                       1,
                                       {std::numeric_limits<double>::quiet_NaN()}}},
                                     "fields[0].values: has 1 values"}),
    [](const auto &paramInfo) { return paramInfo.param.name; });

// Writes text to a file, replacing anything already there.
void writeTextFile(const std::filesystem::path &path, const std::string &text) {
  std::ofstream(path) << text;
}

struct RejectedCallCase {
  std::string name;
  std::string fileName;
  std::vector<ets::VtuField> fields;
  ets::VtuEncoding encoding;
};

class VtuWriterRejectedCall : public ::testing::TestWithParam<RejectedCallCase> {};

TEST_P(VtuWriterRejectedCall, LeavesAnExistingFileUntouched) {
  const std::string previousContents = "previous contents\n";
  const std::string expectedContents = "previous contents\n";
  const ets::test::ScratchDirectory scratch;
  const std::filesystem::path path = scratch.path() / GetParam().fileName;
  writeTextFile(path, previousContents);

  EXPECT_THROW(ets::writeVtu(path, twoRegionMesh(), GetParam().fields, GetParam().encoding),
               ets::InvalidArgumentError);

  EXPECT_EQ(ets::test::fileContents(path), expectedContents);
}

INSTANTIATE_TEST_SUITE_P(
    VtuWriter, VtuWriterRejectedCall,
    ::testing::Values(RejectedCallCase{"InvalidField",
                                       "mesh.vtu",
                                       {{"", ets::FieldLocation::Cell, 1, {1.0, 2.0}}},
                                       ets::VtuEncoding::Ascii},
                      RejectedCallCase{"WrongExtension", "mesh.txt", {}, ets::VtuEncoding::Ascii}),
    [](const auto &paramInfo) { return paramInfo.param.name; });

TEST_P(VtuWriterFile, ReplacesALongerExistingFileCompletely) {
  const ets::test::ScratchDirectory scratch;
  const std::filesystem::path path = scratch.path() / "mesh.vtu";
  writeTextFile(path, std::string(100000, '#'));

  ets::writeVtu(path, twoRegionMesh(), NO_FIELDS, GetParam());

  const std::string contents = ets::test::fileContents(path);
  EXPECT_THAT(contents, Not(HasSubstr("#")));
  EXPECT_THAT(contents, EndsWith("</VTKFile>\n"));
}

TEST_P(VtuWriterFile, ThrowsFileErrorNamingThePathWhenItCannotBeOpened) {
  const ets::test::ScratchDirectory scratch;
  const std::filesystem::path path = scratch.path() / "missing-directory" / "mesh.vtu";

  EXPECT_THAT([&] { ets::writeVtu(path, twoRegionMesh(), NO_FIELDS, GetParam()); },
              ThrowsMessage<ets::FileError>(
                  AllOf(HasSubstr("cannot open .vtu file \"" + path.string() + "\""),
                        HasSubstr("No such file or directory"))));
}

TEST_P(VtuWriterFile, ThrowsFileErrorNamingThePathWhenWritingFails) {
  // Writing to /dev/full always fails with "No space left on device", like a full disk.
  const ets::test::ScratchDirectory scratch;
  const std::filesystem::path path = scratch.path() / "mesh.vtu";
  std::filesystem::create_symlink("/dev/full", path);

  EXPECT_THAT([&] { ets::writeVtu(path, twoRegionMesh(), NO_FIELDS, GetParam()); },
              ThrowsMessage<ets::FileError>(
                  AllOf(HasSubstr("cannot write .vtu file \"" + path.string() + "\""),
                        HasSubstr("No space left on device"))));
}

// The fields of both golden files.
const std::vector<ets::VtuField> GOLDEN_FIELDS{
    {"potential", ets::FieldLocation::Point, 1, {0.0, 0.5, -1.25, 1e-3, 0.1}},
    {"current_density", ets::FieldLocation::Cell, 3, {1.0, 0.0, -2.5e6, 0.0, 3e-7, 4.0}},
    {"conductivity", ets::FieldLocation::Cell, 1, {5.8e7, 0.0}}};

TEST(VtuWriterLayout, WritesTheReviewedGoldenFileExactly) {
  // tests/fixtures/vtu/two-regions.vtu was written by hand from D-108 and checked
  // against VTK's own reader (see the README there).
  const ets::test::ScratchDirectory scratch;
  const std::filesystem::path path = scratch.path() / "two-regions.vtu";

  ets::writeVtu(path, twoRegionMesh(), GOLDEN_FIELDS);

  EXPECT_EQ(ets::test::fileContents(path),
            ets::test::fileContents(ets::test::FIXTURE_DIRECTORY / "vtu" / "two-regions.vtu"));
}

TEST(VtuWriterLayout, WritesTheReviewedBinaryGoldenFileExactly) {
  // tests/fixtures/vtu/two-regions-binary.vtu was built by make_two_regions_binary.py
  // from D-114, not by the writer, and checked against VTK's own reader (see the README).
  const ets::test::ScratchDirectory scratch;
  const std::filesystem::path path = scratch.path() / "two-regions-binary.vtu";

  ets::writeVtu(path, twoRegionMesh(), GOLDEN_FIELDS, ets::VtuEncoding::Binary);

  EXPECT_EQ(
      ets::test::fileContents(path),
      ets::test::fileContents(ets::test::FIXTURE_DIRECTORY / "vtu" / "two-regions-binary.vtu"));
}

} // namespace
