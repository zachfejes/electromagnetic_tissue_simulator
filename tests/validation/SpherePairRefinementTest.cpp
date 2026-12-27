// The sphere pair study (label `rigorous`, D-163, D-169): the octant of SpherePair.hpp at four box
// sizes, three, four, six and eight times the spheres' spacing, each with grounded and with
// natural walls, solved on the build's coarse mesh and two careful-nesting levels.
//
// The open-space answer's error now has two parts: the discretization error, which falls with h,
// and the box's truncation error, which does not. So the study checks three things, D-169's
// criteria:
//
// 1. **At each box size, the mesh converges at order 2.** Without an exact answer for the box,
//    the observed order comes from three nested levels, p = ln((C₀ − C₁)/(C₁ − C₂)) / ln 2:
//    if C_k = C + K h_k^p with h halving at each level, then C₀ − C₁ = K h₁^p (2^p − 1) and
//    C₁ − C₂ = K h₂^p (2^p − 1), whose ratio is 2^p (Oberkampf and Trucano, pp. 25 and 34, use
//    three meshes this way). Held to D-164's band, 1.9 to 2.1.
// 2. **Grounded and natural walls bracket the open-space capacitance.** At each box size, the
//    capacitance extrapolated to h = 0 by Richardson's rule for order 2, C₂ − (C₁ − C₂)/3, is at
//    least C with grounded walls and at most C with natural walls (SpherePair.hpp gives the
//    argument). Each margin must be at least ten times the extrapolation's uncertainty, taken as
//    the shift when the observed order replaces 2 in the rule (the uncertainty Roache's Grid
//    Convergence Index estimates [secondary, via Oberkampf and Trucano, p. 10]).
// 3. **The bracket closes as the box's side cubed.** The pair's far field is a dipole's, so the
//    gap between the two walls' extrapolated capacitances falls as (s/L)³. Its exponent between
//    successive box sizes must be within 5% of 3, as D-164 holds orders to their theory.
//
// Measured in slice 5d's probe (Release; these meshes): orders 2.01 to 2.04; the bracket held at
// every size, with margins at least 55 times the extrapolation's uncertainty; gap exponents 2.99,
// 2.99 and 3.00 between successive sizes; the gap is about 2.4 (s/L)³ of C.
//
// The finest meshes have about 43 000 nodes; the study's sixteen solves of the largest two levels
// take a few minutes in the Debug build.

#include "NestedRefinement.hpp"
#include "RefinementStudy.hpp"
#include "SpherePair.hpp"
#include "ValidationMeshes.hpp"

#include "ets/core/MshReader.hpp"
#include "ets/core/TetrahedralMesh.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <numbers>

namespace {

namespace pair = ets::test::pair;
using pair::Walls;

// The boxes, smallest first: their sides in mm, and the mesh each is in.
struct Box {
  double side;
  const char *meshFile;
};
const std::array<Box, 4> BOXES{{{12.0, "sphere-pair-octant-L12.msh"},
                                {16.0, "sphere-pair-octant.msh"},
                                {24.0, "sphere-pair-octant-L24.msh"},
                                {32.0, "sphere-pair-octant-L32.msh"}}};
constexpr std::array<Walls, 2> WALLS{Walls::Grounded, Walls::Natural};
// The coarse mesh and two careful-nesting levels: the three levels the three-grid order needs.
constexpr int LEVELS = 3;

// The truncation gap's theoretical exponent, 3, less and plus 5% (D-169).
constexpr double GAP_EXPONENT_LOWER_BOUND = 2.85;
constexpr double GAP_EXPONENT_UPPER_BOUND = 3.15;
// How many times the extrapolation's uncertainty each bracket margin must be (D-169).
constexpr double MARGIN_FACTOR = 10.0;

// One box and wall's capacitance on each level, in F, and what follows from them.
struct Series {
  std::array<double, LEVELS> capacitance{};

  // The three-grid observed order.
  [[nodiscard]] double order() const {
    return std::log((capacitance[0] - capacitance[1]) / (capacitance[1] - capacitance[2])) /
           std::numbers::ln2;
  }
  // Richardson's extrapolation to h = 0 for an order-p method.
  [[nodiscard]] double extrapolated(double p) const {
    return capacitance[2] - ((capacitance[1] - capacitance[2]) / (std::pow(2.0, p) - 1.0));
  }
  // The extrapolation for order 2, the theory's.
  [[nodiscard]] double extrapolated() const { return extrapolated(2.0); }
  // The extrapolation's uncertainty: how far it moves when the observed order replaces 2.
  [[nodiscard]] double uncertainty() const {
    return std::abs(extrapolated(order()) - extrapolated());
  }
};

class SpherePairRefinement : public ::testing::Test {
protected:
  // Solved once for the whole suite.
  static void SetUpTestSuite() {
    const double exact = pair::exactCapacitance();
    std::cout << "box/spacing, walls, C on levels 0..2 (F), order, extrapolated error\n";
    for (std::size_t box = 0; box < BOXES.size(); ++box) {
      for (std::size_t walls = 0; walls < WALLS.size(); ++walls) {
        ets::TetrahedralMesh mesh = ets::readMsh(
            ets::test::VALIDATION_MESH_DIRECTORY / BOXES.at(box).meshFile, pair::LENGTH_SCALE);
        Series &result = series.at(box).at(walls);
        for (int level = 0; level < LEVELS; ++level) {
          if (level > 0) {
            mesh = ets::test::refineNested(mesh, pair::surfaces());
          }
          result.capacitance.at(static_cast<std::size_t>(level)) =
              pair::capacitanceOf(pair::solve(mesh, WALLS.at(walls)));
        }
        std::cout << BOXES.at(box).side / (pair::CENTRE_SEPARATION / pair::LENGTH_SCALE) << ", "
                  << (WALLS.at(walls) == Walls::Grounded ? "grounded" : "natural") << ", "
                  << result.capacitance[0] << " " << result.capacitance[1] << " "
                  << result.capacitance[2] << ", " << result.order() << ", "
                  << (result.extrapolated() - exact) / exact << '\n';
      }
    }
  }

  // The capacitances, by box and walls (grounded first).
  static inline std::array<std::array<Series, 2>, 4> series{};
};

TEST_F(SpherePairRefinement, MeshOrderOfTheCapacitanceIsTwoAtEveryBoxSize) {
  for (std::size_t box = 0; box < BOXES.size(); ++box) {
    for (std::size_t walls = 0; walls < WALLS.size(); ++walls) {
      const double order = series.at(box).at(walls).order();
      EXPECT_GE(order, ets::test::SECOND_ORDER_LOWER_BOUND) << "box " << box << " walls " << walls;
      EXPECT_LE(order, ets::test::SECOND_ORDER_UPPER_BOUND) << "box " << box << " walls " << walls;
    }
  }
}

TEST_F(SpherePairRefinement, GroundedAndNaturalWallsBracketTheOpenSpaceCapacitance) {
  const double exact = pair::exactCapacitance();
  for (std::size_t box = 0; box < BOXES.size(); ++box) {
    const Series &grounded = series.at(box).at(0);
    const Series &natural = series.at(box).at(1);
    EXPECT_GE(grounded.extrapolated() - exact, MARGIN_FACTOR * grounded.uncertainty())
        << "box " << box;
    EXPECT_GE(exact - natural.extrapolated(), MARGIN_FACTOR * natural.uncertainty())
        << "box " << box;
  }
}

TEST_F(SpherePairRefinement, TheBracketClosesAsTheCubeOfTheBoxSize) {
  for (std::size_t box = 1; box < BOXES.size(); ++box) {
    const auto gap = [](std::size_t index) {
      return series.at(index).at(0).extrapolated() - series.at(index).at(1).extrapolated();
    };
    const double exponent =
        std::log(gap(box - 1) / gap(box)) / std::log(BOXES.at(box).side / BOXES.at(box - 1).side);
    std::cout << "gap exponent from box " << box - 1 << " to " << box << ": " << exponent << '\n';
    EXPECT_GE(exponent, GAP_EXPONENT_LOWER_BOUND) << "boxes " << box - 1 << " to " << box;
    EXPECT_LE(exponent, GAP_EXPONENT_UPPER_BOUND) << "boxes " << box - 1 << " to " << box;
  }
}

} // namespace
