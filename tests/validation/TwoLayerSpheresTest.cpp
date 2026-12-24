// The two-layer spheres benchmark on the coarse octant, on every PR (label `validation`, D-160),
// and the discrete equivalence of the octant and the full shell (D-165 (c)).
//
// As for the concentric spheres, the coarse mesh's errors are a few per cent and each bound is
// the measured value plus 10%, a regression check that Gmsh's fixed mesh (D-159) makes
// reproducible. What this benchmark adds is the interface: two materials meeting on a curved
// surface, across which E jumps by ε₂/ε₁ = 4 while D · n is continuous.
//
// The equivalence tests solve the octant and the full shell made from it by three reflections
// (reflectAcrossPlane), whose first nodes are the octant's own. TwoLayerSpheres.hpp gives the
// argument that the two discrete solutions agree exactly; here they must agree to the solver's
// tolerance, and the full shell's charge and energy must be eight times the octant's.

#include "TwoLayerSpheres.hpp"
#include "MeshReflection.hpp"
#include "ValidationMeshes.hpp"

#include "ElectrostaticTestMeshes.hpp"

#include "ets/core/MshReader.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/Tensor3.hpp"
#include "ets/solvers/CapacitanceMatrix.hpp"
#include "ets/solvers/FixedPotential.hpp"
#include "ets/solvers/Natural.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <tuple>
#include <vector>

namespace {

namespace layers = ets::test::layers;
using ets::test::PlaneNormal;
using ets::test::reflectAcrossPlane;

ets::TetrahedralMesh coarseOctant() {
  return ets::readMsh(ets::test::VALIDATION_MESH_DIRECTORY / "two-layer-octant.msh",
                      layers::LENGTH_SCALE);
}

layers::Solved coarse() { return layers::solve(coarseOctant()); }

// The full shell: the coarse octant reflected across x = 0, then y = 0, then z = 0. Each
// reflection keeps the nodes it is given at their indices, so the octant's nodes come first.
ets::TetrahedralMesh coarseFullShellMesh() {
  ets::TetrahedralMesh mesh = coarseOctant();
  mesh = reflectAcrossPlane(mesh, PlaneNormal::X, "symmetry-x");
  mesh = reflectAcrossPlane(mesh, PlaneNormal::Y, "symmetry-y");
  mesh = reflectAcrossPlane(mesh, PlaneNormal::Z, "symmetry-z");
  return mesh;
}

layers::Solved coarseFullShell() { return layers::solve(coarseFullShellMesh()); }

// Bounds on the coarse octant's errors: the measured value (Gmsh 4.15.2, two-layer-octant.geo
// with meshSize 0.25) plus 10%, rounded up. Measured: potential 2.593e-2, field 1.557e-1,
// capacitance 1.180e-2, nodal 3.480e-2.
constexpr double POTENTIAL_ERROR_BOUND = 2.9e-2;
constexpr double FIELD_ERROR_BOUND = 1.8e-1;
constexpr double CAPACITANCE_ERROR_BOUND = 1.3e-2;
constexpr double NODAL_ERROR_BOUND = 3.9e-2;

// Identities that hold exactly for the exact discrete solutions, and to the solves' residuals
// for the computed ones; the solver guarantees a backward error of at most 1e-10 (D-144).
// Measured: charge balance 1.6e-15, W = ½QV 1.3e-15; octant against full shell, potentials
// 1.3e-15 V-relative, charge 4.3e-15, energy 5.4e-15.
constexpr double DISCRETE_IDENTITY_TOLERANCE = 1e-10;

TEST(TwoLayerSpheres, PotentialIsCloseToTheExactPotentialInL2) {
  EXPECT_LT(layers::errorsOf(coarse()).potential, POTENTIAL_ERROR_BOUND);
}

TEST(TwoLayerSpheres, FieldIsCloseToTheExactFieldInL2) {
  EXPECT_LT(layers::errorsOf(coarse()).field, FIELD_ERROR_BOUND);
}

TEST(TwoLayerSpheres, NodalPotentialsAreCloseToTheExactPotential) {
  EXPECT_LT(layers::errorsOf(coarse()).nodalPotential, NODAL_ERROR_BOUND);
}

TEST(TwoLayerSpheres, InnerSphereChargeIsAnEighthOfTheExactCapacitanceTimesTheVoltage) {
  const double exactOctantCharge = layers::exactCapacitance() * layers::VOLTAGE / layers::OCTANTS;

  EXPECT_NEAR(coarse().solution.surfaceCharges.at("inner"), exactOctantCharge,
              CAPACITANCE_ERROR_BOUND * exactOctantCharge);
}

TEST(TwoLayerSpheres, ChargesOnTheTwoSpheresBalance) {
  const layers::Solved solved = coarse();
  const double inner = solved.solution.surfaceCharges.at("inner");

  EXPECT_NEAR(solved.solution.surfaceCharges.at("outer"), -inner,
              DISCRETE_IDENTITY_TOLERANCE * std::abs(inner));
}

TEST(TwoLayerSpheres, EnergyIsHalfTheInnerChargeTimesTheVoltage) {
  const layers::Solved solved = coarse();
  const double halfChargeTimesVoltage =
      0.5 * solved.solution.surfaceCharges.at("inner") * layers::VOLTAGE;

  EXPECT_NEAR(solved.solution.energy, halfChargeTimesVoltage,
              DISCRETE_IDENTITY_TOLERANCE * halfChargeTimesVoltage);
}

TEST(TwoLayerSpheres, EnergyIsAnEighthOfHalfTheExactCapacitanceTimesTheVoltageSquared) {
  const double exactOctantEnergy =
      0.5 * layers::exactCapacitance() * layers::VOLTAGE * layers::VOLTAGE / layers::OCTANTS;

  EXPECT_NEAR(coarse().solution.energy, exactOctantEnergy,
              CAPACITANCE_ERROR_BOUND * exactOctantEnergy);
}

TEST(TwoLayerSpheres, CapacitanceMatrixGivesAnEighthOfTheExactCapacitance) {
  const ets::TetrahedralMesh mesh = coarseOctant();
  const ets::MaterialAssignment materials(
      mesh,
      {ets::test::dielectric("inner-layer", ets::Tensor3::isotropic(layers::INNER_PERMITTIVITY)),
       ets::test::dielectric("outer-layer", ets::Tensor3::isotropic(layers::OUTER_PERMITTIVITY))});
  const std::vector<std::string> terminals{"inner"};
  const double exactOctantCapacitance = layers::exactCapacitance() / layers::OCTANTS;

  const ets::CapacitanceMatrix matrix =
      ets::capacitanceMatrix(mesh, materials, ets::test::STATIC_POINT, terminals,
                             {{"outer", ets::FixedPotential{.voltage = 0.0}},
                              {"interface", ets::Natural{}},
                              {"symmetry-x", ets::Natural{}},
                              {"symmetry-y", ets::Natural{}},
                              {"symmetry-z", ets::Natural{}}});

  EXPECT_NEAR(matrix.at("inner", "inner"), exactOctantCapacitance,
              CAPACITANCE_ERROR_BOUND * exactOctantCapacitance);
}

TEST(TwoLayerSpheresOctant, PotentialsEqualTheFullShellsAtTheOctantsNodes) {
  const layers::Solved octant = coarse();
  const layers::Solved full = coarseFullShell();

  ASSERT_GT(full.mesh.nodes().size(), octant.mesh.nodes().size());
  for (std::size_t node = 0; node < octant.mesh.nodes().size(); ++node) {
    ASSERT_NEAR(octant.solution.potential.at(node), full.solution.potential.at(node),
                DISCRETE_IDENTITY_TOLERANCE * layers::VOLTAGE)
        << "node " << node;
  }
}

TEST(TwoLayerSpheresOctant, FullShellsChargeIsEightTimesTheOctants) {
  const double octantCharge = coarse().solution.surfaceCharges.at("inner");
  const double fullCharge = coarseFullShell().solution.surfaceCharges.at("inner");

  EXPECT_NEAR(fullCharge, layers::OCTANTS * octantCharge,
              DISCRETE_IDENTITY_TOLERANCE * std::abs(fullCharge));
}

TEST(TwoLayerSpheresOctant, FullShellsEnergyIsEightTimesTheOctants) {
  const double octantEnergy = coarse().solution.energy;
  const double fullEnergy = coarseFullShell().solution.energy;

  EXPECT_NEAR(fullEnergy, layers::OCTANTS * octantEnergy, DISCRETE_IDENTITY_TOLERANCE * fullEnergy);
}

TEST(TwoLayerSpheresOctant, FullShellsCopiesShareTheirCutPlaneNodes) {
  // Eight copies of the octant that did not share their cut-plane nodes would each solve the
  // octant's problem on their own, and pass the three tests above while proving nothing: the
  // full shell must be one conforming mesh, with no two nodes at the same place.
  const ets::TetrahedralMesh full = coarseFullShellMesh();
  std::vector<ets::Vector3> nodes(full.nodes().begin(), full.nodes().end());
  const auto byCoordinates = [](const ets::Vector3 &left, const ets::Vector3 &right) {
    return std::tie(left.x, left.y, left.z) < std::tie(right.x, right.y, right.z);
  };
  std::ranges::sort(nodes, byCoordinates);

  for (std::size_t node = 1; node < nodes.size(); ++node) {
    ASSERT_TRUE(byCoordinates(nodes.at(node - 1), nodes.at(node)))
        << "two nodes at (" << nodes.at(node).x << ", " << nodes.at(node).y << ", "
        << nodes.at(node).z << ") m";
  }
}

} // namespace
