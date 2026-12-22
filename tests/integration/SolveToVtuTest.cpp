// End-to-end test: an electrostatic solve on a generated mesh, with its potential, field and
// displacement written to `.vtu` and read back (D-111, D-154).

#include "ScratchDirectory.hpp"
#include "VtuTestReader.hpp"
#include "ets/core/BoxMeshGenerator.hpp"
#include "ets/core/BoxMeshSpec.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/core/VtuEncoding.hpp"
#include "ets/core/VtuWriter.hpp"
#include "ets/physics/Material.hpp"
#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/OperatingPoint.hpp"
#include "ets/physics/PropertyModel.hpp"
#include "ets/physics/Tensor3.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"
#include "ets/solvers/ElectrostaticSolver.hpp"
#include "ets/solvers/ElectrostaticVtuFields.hpp"
#include "ets/solvers/FixedPotential.hpp"
#include "ets/solvers/Natural.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

namespace {

using ets::Material;
using ets::PropertyModel;
using ets::Tensor3;
using ::testing::Contains;
using ::testing::ElementsAreArray;
using ::testing::Pair;

class SolveToVtu : public ::testing::TestWithParam<ets::VtuEncoding> {};

INSTANTIATE_TEST_SUITE_P(Integration, SolveToVtu,
                         ::testing::Values(ets::VtuEncoding::Ascii, ets::VtuEncoding::Binary),
                         [](const auto &paramInfo) {
                           return paramInfo.param == ets::VtuEncoding::Ascii ? "Ascii" : "Binary";
                         });

// Two dielectric layers along z, rotated and perturbed so no geometry is axis-aligned (D-65).
ets::BoxMeshSpec twoLayerSpec() {
  return ets::BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "fat", .thickness = 0.002, .cells = 2},
                 {.name = "muscle", .thickness = 0.003, .cells = 2}},
      .crossSectionSize = {0.004, 0.004},
      .crossSectionCells = {2, 2},
      .transform = ets::BoxTransform{.rotationAxis = {1.0, -1.0, 2.0},
                                     .rotationAngle = 0.4,
                                     .translation = {0.1, 0.0, -0.05}},
      .perturbation = ets::BoxPerturbation{.fraction = 0.1, .seed = 3},
  };
}

// A material with relative permittivity `permittivity`; σ and μᵣ play no part in electrostatics.
Material dielectric(const std::string &name, double permittivity) {
  return {name, PropertyModel::constant(Tensor3::isotropic(0.0)),
          PropertyModel::constant(Tensor3::isotropic(permittivity)),
          PropertyModel::constant(Tensor3::isotropic(1.0))};
}

// The components of `vectors`, x, y and z of the first, then of the next: the layout of a
// 3-component `.vtu` array, written here independently of the library.
std::vector<double> components(const std::vector<ets::Vector3> &vectors) {
  std::vector<double> values;
  for (const ets::Vector3 &vector : vectors) {
    values.push_back(vector.x);
    values.push_back(vector.y);
    values.push_back(vector.z);
  }
  return values;
}

TEST_P(SolveToVtu, WritesThePotentialFieldAndDisplacementOfASolve) {
  const ets::TetrahedralMesh mesh = ets::generateBoxMesh(twoLayerSpec());
  const ets::MaterialAssignment materials(mesh,
                                          {dielectric("fat", 5.0), dielectric("muscle", 50.0)});
  const ets::ElectrostaticSolution solution = ets::solveElectrostatics(
      mesh, materials, ets::OperatingPoint{.frequency = 0.0, .temperature = 310.0},
      {{"zmin", ets::FixedPotential{.voltage = 1.0}},
       {"zmax", ets::FixedPotential{.voltage = 0.0}},
       {"xmin", ets::Natural{}},
       {"xmax", ets::Natural{}},
       {"ymin", ets::Natural{}},
       {"ymax", ets::Natural{}}});

  const ets::test::ScratchDirectory scratch;
  const std::filesystem::path path = scratch.path() / "electrostatics.vtu";
  ets::writeVtu(path, mesh, ets::vtuFields(solution), GetParam());

  // ASCII writes each value in the shortest form that reads back exactly and binary copies its
  // bytes (D-113, D-114), so every value must come back unchanged.
  const ets::test::VtuFile file = ets::test::readVtuFile(path);
  EXPECT_THAT(ets::test::namesOf(file.pointData), ElementsAreArray({"potential"}));
  EXPECT_THAT(ets::test::namesOf(file.cellData),
              ElementsAreArray({"region", "electricField", "displacement"}));
  const ets::test::VtuArray &potential = ets::test::arrayNamed(file.pointData, "potential");
  const ets::test::VtuArray &field = ets::test::arrayNamed(file.cellData, "electricField");
  const ets::test::VtuArray &displacement = ets::test::arrayNamed(file.cellData, "displacement");
  EXPECT_THAT(potential.attributes, Contains(Pair("NumberOfComponents", "1")));
  EXPECT_THAT(field.attributes, Contains(Pair("NumberOfComponents", "3")));
  EXPECT_THAT(displacement.attributes, Contains(Pair("NumberOfComponents", "3")));
  EXPECT_THAT(ets::test::doublesOf(potential), ElementsAreArray(solution.potential));
  EXPECT_THAT(ets::test::doublesOf(field), ElementsAreArray(components(solution.electricField)));
  EXPECT_THAT(ets::test::doublesOf(displacement),
              ElementsAreArray(components(solution.displacement)));
}

} // namespace
