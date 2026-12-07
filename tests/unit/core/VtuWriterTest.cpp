#include "ets/core/VtuWriter.hpp"

#include "ScratchDirectory.hpp"
#include "VtuTestReader.hpp"
#include "ets/core/FieldLocation.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/core/VtuField.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

namespace {

using ::testing::Contains;
using ::testing::ElementsAre;
using ::testing::IsSupersetOf;
using ::testing::Pair;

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

// Writes the mesh and fields to a scratch file and reads the file back.
ets::test::VtuFile writeAndRead(const ets::TetrahedralMesh &mesh,
                                std::span<const ets::VtuField> fields) {
  const ets::test::ScratchDirectory scratch;
  const std::filesystem::path path = scratch.path() / "mesh.vtu";
  ets::writeVtu(path, mesh, fields);
  return ets::test::readVtuFile(path);
}

TEST(VtuWriterMesh, WritesEveryNodeAsAPointInNodeOrder) {
  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), NO_FIELDS);

  ASSERT_EQ(file.points.size(), 1U);
  EXPECT_THAT(file.points[0].attributes,
              IsSupersetOf({Pair("type", "Float64"), Pair("NumberOfComponents", "3")}));
  EXPECT_THAT(
      ets::test::doublesOf(file.points[0]),
      ElementsAre(0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0));
}

TEST(VtuWriterMesh, WritesEachTetrahedronsNodesAsItsConnectivity) {
  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), NO_FIELDS);

  const ets::test::VtuArray &connectivity = ets::test::arrayNamed(file.cells, "connectivity");
  EXPECT_THAT(connectivity.attributes, Contains(Pair("type", "Int64")));
  EXPECT_THAT(ets::test::integersOf(connectivity), ElementsAre(0, 1, 2, 3, 1, 2, 3, 4));
}

TEST(VtuWriterMesh, WritesTheEndOfEachTetrahedronsConnectivityAsItsOffset) {
  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), NO_FIELDS);

  const ets::test::VtuArray &offsets = ets::test::arrayNamed(file.cells, "offsets");
  EXPECT_THAT(offsets.attributes, Contains(Pair("type", "Int64")));
  EXPECT_THAT(ets::test::integersOf(offsets), ElementsAre(4, 8));
}

TEST(VtuWriterMesh, WritesEveryCellAsAVtkTetrahedron) {
  constexpr std::int64_t VTK_TETRA = 10;

  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), NO_FIELDS);

  const ets::test::VtuArray &types = ets::test::arrayNamed(file.cells, "types");
  EXPECT_THAT(types.attributes, Contains(Pair("type", "UInt8")));
  EXPECT_THAT(ets::test::integersOf(types), ElementsAre(VTK_TETRA, VTK_TETRA));
}

TEST(VtuWriterMesh, DeclaresTheNumberOfPointsAndCells) {
  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), NO_FIELDS);

  EXPECT_THAT(file.pieceAttributes,
              ElementsAre(Pair("NumberOfCells", "2"), Pair("NumberOfPoints", "5")));
}

TEST(VtuWriterMesh, DeclaresAVersion1UnstructuredGridWith64BitHeaders) {
  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), NO_FIELDS);

  EXPECT_THAT(file.fileAttributes,
              ElementsAre(Pair("byte_order", "LittleEndian"), Pair("header_type", "UInt64"),
                          Pair("type", "UnstructuredGrid"), Pair("version", "1.0")));
}

TEST(VtuWriterRegions, NumbersEachCellsRegionAmongTheVolumeRegionsOnly) {
  // Mesh regions copper (0), terminal (1, a surface), air (2): air is the second volume.
  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), NO_FIELDS);

  const ets::test::VtuArray &region = ets::test::arrayNamed(file.cellData, "region");
  EXPECT_THAT(region.attributes, Contains(Pair("type", "UInt32")));
  EXPECT_THAT(ets::test::integersOf(region), ElementsAre(0, 1));
}

TEST(VtuWriterRegions, StoresTheVolumeRegionNamesInTheirNumberOrder) {
  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), NO_FIELDS);

  const ets::test::VtuArray &names = ets::test::arrayNamed(file.fieldData, "region_names");
  EXPECT_THAT(names.attributes,
              IsSupersetOf({Pair("type", "String"), Pair("NumberOfTuples", "2")}));
  EXPECT_THAT(ets::test::stringsOf(names), ElementsAre("copper", "air"));
}

TEST(VtuWriterRegions, StoresMultiByteUtf8NamesByteForByte) {
  // "Kupfer" with u-umlaut (C3 BC) and "Luft" with a euro sign (E2 82 AC): bytes above 127.
  const ets::TetrahedralMesh mesh{
      {{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}, {1.0, 1.0, 1.0}},
      {{{0, 1, 2, 3}, 0}, {{1, 2, 3, 4}, 1}},
      {},
      {{"K\xC3\xBCpfer", ets::RegionKind::Volume, std::nullopt},
       {"Luft\xE2\x82\xAC", ets::RegionKind::Volume, std::nullopt}}};

  const ets::test::VtuFile file = writeAndRead(mesh, NO_FIELDS);

  EXPECT_THAT(ets::test::stringsOf(ets::test::arrayNamed(file.fieldData, "region_names")),
              ElementsAre("K\xC3\xBCpfer", "Luft\xE2\x82\xAC"));
}

TEST(VtuWriterFields, WritesAPointScalarFieldAsPointData) {
  const std::vector<ets::VtuField> fields{
      {"potential", ets::FieldLocation::Point, 1, {0.0, 1.5, -2.0, 4.0, 8.0}}};

  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), fields);

  const ets::test::VtuArray &potential = ets::test::arrayNamed(file.pointData, "potential");
  EXPECT_THAT(potential.attributes, Contains(Pair("type", "Float64")));
  EXPECT_THAT(ets::test::doublesOf(potential), ElementsAre(0.0, 1.5, -2.0, 4.0, 8.0));
}

TEST(VtuWriterFields, WritesACellScalarFieldAsCellData) {
  const std::vector<ets::VtuField> fields{
      {"conductivity", ets::FieldLocation::Cell, 1, {5.8e7, 0.0}}};

  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), fields);

  EXPECT_THAT(ets::test::namesOf(file.pointData), ::testing::IsEmpty());
  const ets::test::VtuArray &conductivity = ets::test::arrayNamed(file.cellData, "conductivity");
  EXPECT_THAT(conductivity.attributes, Contains(Pair("type", "Float64")));
  EXPECT_THAT(ets::test::doublesOf(conductivity), ElementsAre(5.8e7, 0.0));
}

TEST(VtuWriterFields, DeclaresAVectorFieldsThreeComponents) {
  const std::vector<ets::VtuField> fields{
      {"current_density", ets::FieldLocation::Cell, 3, {1.0, 2.0, 3.0, -4.0, -5.0, -6.0}}};

  const ets::test::VtuFile file = writeAndRead(twoRegionMesh(), fields);

  const ets::test::VtuArray &current = ets::test::arrayNamed(file.cellData, "current_density");
  EXPECT_THAT(current.attributes, Contains(Pair("NumberOfComponents", "3")));
  EXPECT_THAT(ets::test::doublesOf(current), ElementsAre(1.0, 2.0, 3.0, -4.0, -5.0, -6.0));
}

} // namespace
