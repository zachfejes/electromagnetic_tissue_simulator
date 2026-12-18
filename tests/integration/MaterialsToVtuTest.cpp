// End-to-end test: materials assigned to a generated mesh, evaluated at an operating point
// with per-region temperatures, and the conductivity written to `.vtu` as a tensor field
// (D-127, D-134).

#include "ScratchDirectory.hpp"
#include "VtuTestReader.hpp"
#include "ets/core/BoxMeshGenerator.hpp"
#include "ets/core/BoxMeshSpec.hpp"
#include "ets/core/FieldLocation.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/VtuEncoding.hpp"
#include "ets/core/VtuField.hpp"
#include "ets/core/VtuWriter.hpp"
#include "ets/physics/Material.hpp"
#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/MaterialProperties.hpp"
#include "ets/physics/OperatingPoint.hpp"
#include "ets/physics/PropertyModel.hpp"
#include "ets/physics/PropertyTable.hpp"
#include "ets/physics/Tensor3.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace {

using ets::Material;
using ets::PropertyModel;
using ets::Tensor3;
using ::testing::Contains;
using ::testing::ElementsAre;
using ::testing::Pair;

class MaterialsToVtu : public ::testing::TestWithParam<ets::VtuEncoding> {};

INSTANTIATE_TEST_SUITE_P(Integration, MaterialsToVtu,
                         ::testing::Values(ets::VtuEncoding::Ascii, ets::VtuEncoding::Binary),
                         [](const auto &paramInfo) {
                           return paramInfo.param == ets::VtuEncoding::Ascii ? "Ascii" : "Binary";
                         });

// Three layers along z, rotated and perturbed so no geometry is axis-aligned (D-65).
ets::BoxMeshSpec threeLayerSpec() {
  return ets::BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "skin", .thickness = 0.002, .cells = 1},
                 {.name = "bone", .thickness = 0.005, .cells = 2},
                 {.name = "brain", .thickness = 0.01, .cells = 2}},
      .crossSectionSize = {0.02, 0.02},
      .crossSectionCells = {2, 2},
      .transform = ets::BoxTransform{.rotationAxis = {1.0, -1.0, 2.0},
                                     .rotationAngle = 0.4,
                                     .translation = {0.1, 0.0, -0.05}},
      .perturbation = ets::BoxPerturbation{.fraction = 0.1, .seed = 7},
  };
}

std::vector<Material> threeMaterials() {
  const PropertyModel unity = PropertyModel::constant(Tensor3::isotropic(1.0));
  // Skin: σ = T / (1000 K) S/m, a formula of temperature.
  const Material skin{"skin", PropertyModel::formula([](double /*frequency*/, double temperature) {
                        return Tensor3::isotropic(temperature / 1000.0);
                      }),
                      unity, unity};
  // Bone: σ tabulated over temperature, 0.25 S/m at 300 K to 0.75 S/m at 320 K.
  const Material bone{"bone",
                      PropertyModel::table(ets::PropertyTable::overTemperature(
                          {300.0, 320.0}, {Tensor3::isotropic(0.25), Tensor3::isotropic(0.75)})),
                      unity, unity};
  // Brain: anisotropic, with off-diagonal terms.
  const Material brain{
      "brain",
      PropertyModel::constant(Tensor3{{0.375, 0.125, 0.0, 0.125, 0.25, 0.0, 0.0, 0.0, 0.5}}), unity,
      unity};
  return {skin, bone, brain};
}

TEST_P(MaterialsToVtu, WritesEachRegionsConductivityTensorAtItsOwnTemperature) {
  const ets::TetrahedralMesh mesh = ets::generateBoxMesh(threeLayerSpec());
  const ets::MaterialAssignment assignment(mesh, threeMaterials());
  const ets::OperatingPoint point{
      .frequency = 1000.0, .temperature = 310.0, .regionTemperatures = {{"skin", 312.5}}};

  const std::vector<std::optional<ets::MaterialProperties>> properties = assignment.evaluate(point);
  std::vector<double> conductivity;
  for (const ets::Tetrahedron &tetrahedron : mesh.tetrahedra()) {
    const std::optional<ets::MaterialProperties> &entry = properties.at(tetrahedron.region);
    if (!entry.has_value()) {
      FAIL() << "region " << tetrahedron.region << " has no properties";
    }
    const Tensor3 &sigma = entry->conductivity;
    conductivity.insert(conductivity.end(), sigma.components.begin(), sigma.components.end());
  }
  const ets::test::ScratchDirectory scratch;
  const std::filesystem::path path = scratch.path() / "conductivity.vtu";
  ets::writeVtu(
      path, mesh,
      std::vector<ets::VtuField>{{"conductivity", ets::FieldLocation::Cell, 9, conductivity}},
      GetParam());

  const ets::test::VtuFile file = ets::test::readVtuFile(path);
  const ets::test::VtuArray &written = ets::test::arrayNamed(file.cellData, "conductivity");
  EXPECT_THAT(written.attributes, Contains(Pair("NumberOfComponents", "9")));
  const std::vector<std::string> names =
      ets::test::stringsOf(ets::test::arrayNamed(file.fieldData, "region_names"));
  ASSERT_THAT(names, ElementsAre("skin", "bone", "brain"));
  // Skin at its own 312.5 K; bone at the default 310 K, halfway along its table.
  const std::map<std::string, std::array<double, 9>> expected{
      {"skin", {0.3125, 0.0, 0.0, 0.0, 0.3125, 0.0, 0.0, 0.0, 0.3125}},
      {"bone", {0.5, 0.0, 0.0, 0.0, 0.5, 0.0, 0.0, 0.0, 0.5}},
      {"brain", {0.375, 0.125, 0.0, 0.125, 0.25, 0.0, 0.0, 0.0, 0.5}}};
  const std::vector<std::int64_t> regions =
      ets::test::integersOf(ets::test::arrayNamed(file.cellData, "region"));
  const std::vector<double> values = ets::test::doublesOf(written);
  ASSERT_EQ(regions.size(), mesh.tetrahedra().size());
  ASSERT_EQ(values.size(), 9 * regions.size());
  for (std::size_t cell = 0; cell < regions.size(); ++cell) {
    const std::string &region = names.at(static_cast<std::size_t>(regions[cell]));
    const std::vector<double> tensor(values.begin() + static_cast<std::ptrdiff_t>(9 * cell),
                                     values.begin() + static_cast<std::ptrdiff_t>(9 * (cell + 1)));
    EXPECT_THAT(tensor, ::testing::ElementsAreArray(expected.at(region)))
        << "cell " << cell << " in " << region;
  }
}

} // namespace
