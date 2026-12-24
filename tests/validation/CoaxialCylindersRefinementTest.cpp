// The coaxial section refinement study (label `rigorous`, D-160, D-163, D-164): the benchmark
// solved on the build's coarse mesh of coaxial-section.geo (largest edge 0.5 mm) and on three
// levels refined from it by careful nesting, its errors checked to fall at the rates first-order
// elements guarantee on a second curved geometry, with a logarithmic potential.
//
// Careful nesting (D-163, docs/careful-nesting.md) places each new node on the two cylinders onto
// its exact cylinder; the end caps are flat, and a cylinder's projection keeps a rim node on its
// cap. The rims, where a cylinder meets a cap at a right angle with the fixed and natural
// conditions on either side, are no singularity: the exact solution is smooth up to them, so the
// theoretical orders of D-164 hold (Li, Melenk, Wohlmuth and Zou, Appl. Numer. Math. 60, 2010,
// Theorems 4.2 and 4.6, for the curved surfaces). Measured: potential orders 1.95, 1.97, 1.99;
// field 0.99, 1.00, 1.00; capacitance 1.98, 1.99, 2.00; nodal 1.47, 1.62, 1.72.
//
// The finest mesh has 96 000 nodes and its solve takes about 2.5 minutes in the Debug build, so
// the whole section is solved and no symmetry reduction is needed (D-165).

#include "CoaxialCylinders.hpp"
#include "ConvergenceCriteria.hpp"
#include "RefinementStudy.hpp"
#include "ValidationMeshes.hpp"

#include "ets/core/MshReader.hpp"
#include "ets/core/TetrahedralMesh.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <vector>

namespace {

namespace coax = ets::test::coax;
using ets::test::Errors;
using ets::test::FIRST_ORDER_LOWER_BOUND;
using ets::test::FIRST_ORDER_UPPER_BOUND;
using ets::test::LARGEST_ALLOWED_DROP;
using ets::test::largestDrop;
using ets::test::ordersOf;
using ets::test::REFINEMENTS;
using ets::test::SECOND_ORDER_LOWER_BOUND;
using ets::test::SECOND_ORDER_UPPER_BOUND;

class CoaxialCylindersRefinement : public ::testing::Test {
protected:
  // Solved once for the whole suite: the finest solve takes minutes.
  static void SetUpTestSuite() {
    levelErrors = ets::test::refinementStudy(
        ets::readMsh(ets::test::VALIDATION_MESH_DIRECTORY / "coaxial-section.msh",
                     coax::LENGTH_SCALE),
        REFINEMENTS, coax::surfaces(),
        [](const ets::TetrahedralMesh &mesh) { return coax::errorsOf(coax::solve(mesh)); });
  }

  static void TearDownTestSuite() { levelErrors.clear(); }

  // The errors on each level, coarsest first.
  static inline std::vector<Errors> levelErrors;
};

TEST_F(CoaxialCylindersRefinement, EveryRefinementLowersEveryError) {
  for (std::size_t level = 1; level < levelErrors.size(); ++level) {
    const Errors &coarser = levelErrors.at(level - 1);
    const Errors &finer = levelErrors.at(level);
    EXPECT_LT(finer.meanElementSize, coarser.meanElementSize) << "level " << level;
    EXPECT_LT(finer.potential, coarser.potential) << "level " << level;
    EXPECT_LT(finer.field, coarser.field) << "level " << level;
    EXPECT_LT(finer.capacitance, coarser.capacitance) << "level " << level;
    EXPECT_LT(finer.nodalPotential, coarser.nodalPotential) << "level " << level;
  }
}

TEST_F(CoaxialCylindersRefinement, PotentialConvergesAtSecondOrderInL2) {
  const std::vector<double> orders = ordersOf(levelErrors, &Errors::potential);

  EXPECT_GE(orders.back(), SECOND_ORDER_LOWER_BOUND);
  EXPECT_LE(orders.back(), SECOND_ORDER_UPPER_BOUND);
}

TEST_F(CoaxialCylindersRefinement, FieldConvergesAtFirstOrderInL2) {
  const std::vector<double> orders = ordersOf(levelErrors, &Errors::field);

  EXPECT_GE(orders.back(), FIRST_ORDER_LOWER_BOUND);
  EXPECT_LE(orders.back(), FIRST_ORDER_UPPER_BOUND);
}

TEST_F(CoaxialCylindersRefinement, CapacitanceConvergesAtSecondOrder) {
  const std::vector<double> orders = ordersOf(levelErrors, &Errors::capacitance);

  EXPECT_GE(orders.back(), SECOND_ORDER_LOWER_BOUND);
  EXPECT_LE(orders.back(), SECOND_ORDER_UPPER_BOUND);
}

TEST_F(CoaxialCylindersRefinement, NoObservedOrderDipsByMoreThanThreeHundredths) {
  EXPECT_LE(largestDrop(ordersOf(levelErrors, &Errors::potential)), LARGEST_ALLOWED_DROP)
      << "potential";
  EXPECT_LE(largestDrop(ordersOf(levelErrors, &Errors::field)), LARGEST_ALLOWED_DROP) << "field";
  EXPECT_LE(largestDrop(ordersOf(levelErrors, &Errors::capacitance)), LARGEST_ALLOWED_DROP)
      << "capacitance";
}

} // namespace
