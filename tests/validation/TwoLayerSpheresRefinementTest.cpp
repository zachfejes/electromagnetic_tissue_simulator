// The two-layer spheres refinement study (label `rigorous`, D-160, D-163, D-164, D-165): the
// benchmark solved on the build's coarse octant of two-layer-octant.geo (largest edge 0.25 mm)
// and on three levels refined from it by careful nesting, its errors checked to fall at the rates
// first-order elements guarantee across a curved interface between two materials.
//
// Careful nesting (D-163, docs/careful-nesting.md) places each new node on the inner sphere, the
// interface and the outer sphere onto its exact sphere, so the interface stays fitted at every
// level, as the interface theory requires. The cut planes are flat and need no projection.
//
// Theory (D-164): Li, Melenk, Wohlmuth and Zou (Appl. Numer. Math. 60, 2010, Theorems 4.2 and
// 4.6, Example 3.2) prove ‖φ_h − φ‖_L² = O(h²) and ‖E_h − E‖_L² = O(h) for first-order elements on
// meshes fitted to a smooth interface whose polyhedral approximation is O(h²) from it, with no
// logarithmic factor in 3D; the capacitance, from the stored energy, falls as h². The criteria
// are D-164's, as for the concentric spheres. Measured: potential orders 1.91, 1.94, 1.97; field
// 0.98, 0.99, 1.00; capacitance 1.94, 1.96, 1.99; nodal 1.43, 1.55, 1.66.
//
// The study solves one octant, a reduction proven by D-165: TwoLayerSpheres.hpp gives the
// argument and TwoLayerSpheresTest checks the octant against the reflected full shell. The
// finest octant has 150 000 nodes and its solve takes about 14 minutes in the Debug build; the
// full shell to the same level would have eight times as many and not fit the rigorous budget.

#include "ConvergenceCriteria.hpp"
#include "RefinementStudy.hpp"
#include "TwoLayerSpheres.hpp"
#include "ValidationMeshes.hpp"

#include "ets/core/MshReader.hpp"
#include "ets/core/TetrahedralMesh.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <vector>

namespace {

namespace layers = ets::test::layers;
using ets::test::Errors;
using ets::test::FIRST_ORDER_LOWER_BOUND;
using ets::test::FIRST_ORDER_UPPER_BOUND;
using ets::test::LARGEST_ALLOWED_DROP;
using ets::test::largestDrop;
using ets::test::ordersOf;
using ets::test::REFINEMENTS;
using ets::test::SECOND_ORDER_LOWER_BOUND;
using ets::test::SECOND_ORDER_UPPER_BOUND;

class TwoLayerSpheresRefinement : public ::testing::Test {
protected:
  // Solved once for the whole suite: the finest solve takes minutes.
  static void SetUpTestSuite() {
    levelErrors = ets::test::refinementStudy(
        ets::readMsh(ets::test::VALIDATION_MESH_DIRECTORY / "two-layer-octant.msh",
                     layers::LENGTH_SCALE),
        REFINEMENTS, layers::surfaces(),
        [](const ets::TetrahedralMesh &mesh) { return layers::errorsOf(layers::solve(mesh)); });
  }

  static void TearDownTestSuite() { levelErrors.clear(); }

  // The errors on each level, coarsest first.
  static inline std::vector<Errors> levelErrors;
};

TEST_F(TwoLayerSpheresRefinement, EveryRefinementLowersEveryError) {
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

TEST_F(TwoLayerSpheresRefinement, PotentialConvergesAtSecondOrderInL2) {
  const std::vector<double> orders = ordersOf(levelErrors, &Errors::potential);

  EXPECT_GE(orders.back(), SECOND_ORDER_LOWER_BOUND);
  EXPECT_LE(orders.back(), SECOND_ORDER_UPPER_BOUND);
}

TEST_F(TwoLayerSpheresRefinement, FieldConvergesAtFirstOrderInL2) {
  const std::vector<double> orders = ordersOf(levelErrors, &Errors::field);

  EXPECT_GE(orders.back(), FIRST_ORDER_LOWER_BOUND);
  EXPECT_LE(orders.back(), FIRST_ORDER_UPPER_BOUND);
}

TEST_F(TwoLayerSpheresRefinement, CapacitanceConvergesAtSecondOrder) {
  const std::vector<double> orders = ordersOf(levelErrors, &Errors::capacitance);

  EXPECT_GE(orders.back(), SECOND_ORDER_LOWER_BOUND);
  EXPECT_LE(orders.back(), SECOND_ORDER_UPPER_BOUND);
}

TEST_F(TwoLayerSpheresRefinement, NoObservedOrderDipsByMoreThanThreeHundredths) {
  EXPECT_LE(largestDrop(ordersOf(levelErrors, &Errors::potential)), LARGEST_ALLOWED_DROP)
      << "potential";
  EXPECT_LE(largestDrop(ordersOf(levelErrors, &Errors::field)), LARGEST_ALLOWED_DROP) << "field";
  EXPECT_LE(largestDrop(ordersOf(levelErrors, &Errors::capacitance)), LARGEST_ALLOWED_DROP)
      << "capacitance";
}

} // namespace
