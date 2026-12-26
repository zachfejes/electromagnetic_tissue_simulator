// The sphere pair benchmark on the coarse octant, on every PR (label `validation`, D-160, D-169).
//
// The coarse octant has a box four times the spheres' spacing and elements of 0.25 mm at the
// spheres, so each capacitance mixes a discretization error of a few per cent with the box's
// truncation error. Each bound is the measured value plus 10%, a regression check that Gmsh's
// fixed mesh (D-159) makes reproducible; the refinement study (SpherePairRefinementTest)
// separates the two errors and checks the bracket.

#include "SpherePair.hpp"
#include "ValidationMeshes.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <string>

namespace {

namespace pair = ets::test::pair;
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
