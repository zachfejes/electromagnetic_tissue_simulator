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
