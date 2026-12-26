// The sphere pair benchmark on the coarse octant, on every PR (label `validation`, D-160, D-169).
//
// The coarse octant has a box four times the spheres' spacing and elements of 0.25 mm at the
// spheres, so each capacitance mixes a discretization error of a few per cent with the box's
// truncation error. Each bound is the measured value plus 10%, a regression check that Gmsh's
// fixed mesh (D-159) makes reproducible; the refinement study (SpherePairRefinementTest)
// separates the two errors and checks the bracket.

#include "SpherePair.hpp"
#include "MeshReflection.hpp"
#include "ValidationMeshes.hpp"

#include "ets/core/MshReader.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <tuple>
#include <vector>

namespace {

namespace pair = ets::test::pair;
using ets::test::PlaneNormal;
using ets::test::reflectAcrossPlane;
using pair::Walls;

pair::Solved coarse(Walls walls) {
  return pair::solve(ets::test::VALIDATION_MESH_DIRECTORY / "sphere-pair-octant.msh", walls);
}

double relativeError(double capacitance) {
  return std::abs(capacitance - pair::exactCapacitance()) / pair::exactCapacitance();
}

// Bounds on the coarse octant's capacitance error against the open-space value: the measured
// value (Gmsh 4.15.2, sphere-pair-octant.geo with boxSide 16) plus 10%, rounded up. Measured:
// grounded walls 4.798e-2, natural walls 8.554e-3 (smaller, not better: on this mesh the
// discretization error, which raises every capacitance, and the natural box's truncation error,
// which lowers it, partly cancel).
constexpr double GROUNDED_ERROR_BOUND = 5.3e-2;
constexpr double NATURAL_ERROR_BOUND = 9.5e-3;

// The charge balance and W = ½ Σ Q V hold exactly for the exact discrete solution, and to the
// solve's residual for the computed one; the solver guarantees a backward error of at most 1e-10
// (D-144). Measured: balance 2.5e-15 and 2.7e-15, energy 1.2e-15 and 6.4e-16 (grounded, natural).
constexpr double DISCRETE_IDENTITY_TOLERANCE = 1e-10;

struct WallsCase {
  const char *name;
  Walls walls;
};

const auto WALLS_CASES =
    ::testing::Values(WallsCase{"Grounded", Walls::Grounded}, WallsCase{"Natural", Walls::Natural});

std::string wallsCaseName(const ::testing::TestParamInfo<WallsCase> &testCase) {
  return testCase.param.name;
}

class SpherePairDiscrete : public ::testing::TestWithParam<WallsCase> {};

TEST_P(SpherePairDiscrete, ChargesOnTheFixedSurfacesBalance) {
  // The sphere's charge returns to the mid-plane and, with grounded walls, to the walls.
  const pair::Solved solved = coarse(GetParam().walls);
  double total = 0.0;
  for (const auto &[surface, charge] : solved.solution.surfaceCharges) {
    total += charge;
  }

  EXPECT_NEAR(total, 0.0,
              DISCRETE_IDENTITY_TOLERANCE * std::abs(solved.solution.surfaceCharges.at("sphere")));
}

TEST_P(SpherePairDiscrete, EnergyIsHalfTheChargesTimesTheirVoltages) {
  // W = ½ Σ Q_i V_i (D-141): only the sphere, at V/2, has a non-zero voltage.
  const pair::Solved solved = coarse(GetParam().walls);
  const double halfChargeTimesVoltage =
      0.5 * solved.solution.surfaceCharges.at("sphere") * pair::VOLTAGE / 2.0;

  EXPECT_NEAR(solved.solution.energy, halfChargeTimesVoltage,
              DISCRETE_IDENTITY_TOLERANCE * halfChargeTimesVoltage);
}

INSTANTIATE_TEST_SUITE_P(Walls, SpherePairDiscrete, WALLS_CASES, wallsCaseName);

// The full pair: the coarse octant reflected across the mid-plane, its mirror sphere renamed so it
// can be held at −V/2, then across y = 0 and z = 0. Each reflection keeps the nodes it is given at
// their indices, so the octant's nodes come first.
ets::TetrahedralMesh coarseFullPairMesh() {
  ets::TetrahedralMesh mesh = ets::readMsh(
      ets::test::VALIDATION_MESH_DIRECTORY / "sphere-pair-octant.msh", pair::LENGTH_SCALE);
  mesh = reflectAcrossPlane(mesh, PlaneNormal::X, "midplane", {{"sphere", "sphere-mirror"}});
  mesh = reflectAcrossPlane(mesh, PlaneNormal::Y, "symmetry-y");
  mesh = reflectAcrossPlane(mesh, PlaneNormal::Z, "symmetry-z");
  return mesh;
}

// The octant against the full pair made from it (D-165 (c)). SpherePair.hpp's argument (even in
// y and z, odd in x) says the two discrete solutions agree exactly, so they must agree to the
// solver's tolerance. Measured (grounded, natural): potentials 1.1e-15 and 2.2e-15 V-relative,
// sphere charge 1.0e-15 and 3.6e-15, mirror charge 9.0e-16 and 4.8e-15, energy 6.0e-15 and
// 8.6e-16.
class SpherePairOctant : public ::testing::TestWithParam<WallsCase> {};

TEST_P(SpherePairOctant, PotentialsEqualTheFullPairsAtTheOctantsNodes) {
  const pair::Solved octant = coarse(GetParam().walls);
  const pair::Solved full = pair::solve(coarseFullPairMesh(), GetParam().walls);

  ASSERT_GT(full.mesh.nodes().size(), octant.mesh.nodes().size());
  for (std::size_t node = 0; node < octant.mesh.nodes().size(); ++node) {
    ASSERT_NEAR(octant.solution.potential.at(node), full.solution.potential.at(node),
                DISCRETE_IDENTITY_TOLERANCE * pair::VOLTAGE)
        << "node " << node;
  }
}

TEST_P(SpherePairOctant, FullPairsSphereChargeIsFourTimesTheOctants) {
  const double octantCharge = coarse(GetParam().walls).solution.surfaceCharges.at("sphere");
  const double fullCharge =
      pair::solve(coarseFullPairMesh(), GetParam().walls).solution.surfaceCharges.at("sphere");

  EXPECT_NEAR(fullCharge, pair::SPHERE_COPIES * octantCharge,
              DISCRETE_IDENTITY_TOLERANCE * std::abs(fullCharge));
}

TEST_P(SpherePairOctant, MirrorSphereCarriesTheOppositeCharge) {
  // The potential is odd across the mid-plane, so the mirror sphere's charge is −Q: the
  // antisymmetry that lets the octant hold the mid-plane at 0 V.
  const pair::Solved full = pair::solve(coarseFullPairMesh(), GetParam().walls);
  const double charge = full.solution.surfaceCharges.at("sphere");

  EXPECT_NEAR(full.solution.surfaceCharges.at("sphere-mirror"), -charge,
              DISCRETE_IDENTITY_TOLERANCE * std::abs(charge));
}

TEST_P(SpherePairOctant, FullPairsEnergyIsEightTimesTheOctants) {
  const double octantEnergy = coarse(GetParam().walls).solution.energy;
  const double fullEnergy = pair::solve(coarseFullPairMesh(), GetParam().walls).solution.energy;

  EXPECT_NEAR(fullEnergy, pair::OCTANTS * octantEnergy, DISCRETE_IDENTITY_TOLERANCE * fullEnergy);
}

INSTANTIATE_TEST_SUITE_P(Walls, SpherePairOctant, WALLS_CASES, wallsCaseName);

TEST(SpherePairOctant, FullPairsCopiesShareTheirCutPlaneNodes) {
  // Copies that did not share their cut-plane nodes would each solve the octant's problem on their
  // own, and pass the tests above while proving nothing (as found for the two-layer spheres,
  // docs/audits/mutation-evidence-pr61.md): the full pair must be one conforming mesh, with no two
  // nodes at the same place.
  const ets::TetrahedralMesh full = coarseFullPairMesh();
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

TEST(SpherePair, GroundedWallsCapacitanceIsCloseToTheOpenSpaceValue) {
  EXPECT_LT(relativeError(pair::capacitanceOf(coarse(Walls::Grounded))), GROUNDED_ERROR_BOUND);
}

TEST(SpherePair, NaturalWallsCapacitanceIsCloseToTheOpenSpaceValue) {
  EXPECT_LT(relativeError(pair::capacitanceOf(coarse(Walls::Natural))), NATURAL_ERROR_BOUND);
}

TEST(SpherePair, GroundedWallsGiveMoreCapacitanceThanNaturalWallsOnTheSameMesh) {
  // Exact for the discrete solutions too: the grounded problem is the natural one with the walls'
  // nodes also held at 0 V, so its energy minimum, ½ C V², is at least the natural one's, and
  // strictly greater wherever the natural solution is not 0 V on the walls, as here.
  EXPECT_GT(pair::capacitanceOf(coarse(Walls::Grounded)),
            pair::capacitanceOf(coarse(Walls::Natural)));
}

} // namespace
