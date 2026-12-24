// The concentric-spheres refinement study (label `rigorous`, D-160, D-163, D-164): the benchmark
// solved on the build's coarse mesh of spherical-shell.geo (largest edge 0.5 mm) and on three
// levels refined from it by careful nesting, its errors checked to fall at the rates first-order
// elements guarantee.
//
// Careful nesting (D-163, docs/careful-nesting.md) splits every tetrahedron into eight, halving h,
// and moves each new node on the two spheres onto the exact sphere, so the polyhedral surfaces
// approach the curved ones as O(h²) at every level and the elements keep their shape. Each level
// is refined from the one before in memory: no further Gmsh meshes are made.
//
// Theory (D-164): for first-order elements on meshes fitted to smooth surfaces, Li, Melenk,
// Wohlmuth and Zou (Appl. Numer. Math. 60, 2010, Theorems 4.2 and 4.6) prove
// ‖φ_h − φ‖_L² = O(h²) and ‖E_h − E‖_L² = O(h); the capacitance comes from the stored energy,
// whose error is the square of the energy-norm error, so it falls as h². The observed order
// between two meshes is p = ln(e_c / e_f) / ln(h_c / h_f), with h the mean element size.
//
// The criteria (D-164): the finest pair's order within 5% of theory on both sides (potential and
// capacitance in [1.9, 2.1], field in [0.95, 1.05]); no order dipping by more than 0.03 from one
// pair to the next; and every error, the largest nodal error included, falling at every
// refinement. The nodal error's orders are reported without a threshold (an open question in
// PROJECT.md). Measured: potential orders 1.91, 1.94, 1.97; field 0.97, 0.99, 0.99; capacitance
// 1.96, 1.96, 1.98; nodal 0.97, 1.33, 1.55.
//
// The finest mesh has 143 000 nodes; its solve takes about 14 minutes in the Debug build, within
// the rigorous job's 60-minute budget (D-52), so the whole shell is solved and no symmetry
// reduction is needed (D-165). The study solves once per level and takes the capacitance from
// that solve's charge, Q/V; ConcentricSpheresTest checks capacitanceMatrix on the coarse mesh.

#include "ConcentricSpheres.hpp"
#include "ConvergenceCriteria.hpp"
#include "RefinementStudy.hpp"
#include "ValidationMeshes.hpp"

#include "ets/core/MshReader.hpp"
#include "ets/core/TetrahedralMesh.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <vector>

namespace {

namespace spheres = ets::test::spheres;
using ets::test::Errors;
using ets::test::FIRST_ORDER_LOWER_BOUND;
using ets::test::FIRST_ORDER_UPPER_BOUND;
using ets::test::LARGEST_ALLOWED_DROP;
using ets::test::largestDrop;
using ets::test::ordersOf;
using ets::test::REFINEMENTS;
using ets::test::SECOND_ORDER_LOWER_BOUND;
using ets::test::SECOND_ORDER_UPPER_BOUND;

class ConcentricSpheresRefinement : public ::testing::Test {
protected:
  // Solved once for the whole suite: the finest solve takes minutes.
  static void SetUpTestSuite() {
    levelErrors = ets::test::refinementStudy(
        ets::readMsh(ets::test::VALIDATION_MESH_DIRECTORY / "spherical-shell.msh",
                     spheres::LENGTH_SCALE),
        REFINEMENTS, spheres::surfaces(),
        [](const ets::TetrahedralMesh &mesh) { return spheres::errorsOf(spheres::solve(mesh)); });
  }

  static void TearDownTestSuite() { levelErrors.clear(); }

  // The errors on each level, coarsest first.
  static inline std::vector<Errors> levelErrors;
};

TEST_F(ConcentricSpheresRefinement, EveryRefinementLowersEveryError) {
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

TEST_F(ConcentricSpheresRefinement, PotentialConvergesAtSecondOrderInL2) {
  const std::vector<double> orders = ordersOf(levelErrors, &Errors::potential);

  EXPECT_GE(orders.back(), SECOND_ORDER_LOWER_BOUND);
  EXPECT_LE(orders.back(), SECOND_ORDER_UPPER_BOUND);
}

TEST_F(ConcentricSpheresRefinement, FieldConvergesAtFirstOrderInL2) {
  const std::vector<double> orders = ordersOf(levelErrors, &Errors::field);

  EXPECT_GE(orders.back(), FIRST_ORDER_LOWER_BOUND);
  EXPECT_LE(orders.back(), FIRST_ORDER_UPPER_BOUND);
}

TEST_F(ConcentricSpheresRefinement, CapacitanceConvergesAtSecondOrder) {
  const std::vector<double> orders = ordersOf(levelErrors, &Errors::capacitance);

  EXPECT_GE(orders.back(), SECOND_ORDER_LOWER_BOUND);
  EXPECT_LE(orders.back(), SECOND_ORDER_UPPER_BOUND);
}

TEST_F(ConcentricSpheresRefinement, NoObservedOrderDipsByMoreThanThreeHundredths) {
  EXPECT_LE(largestDrop(ordersOf(levelErrors, &Errors::potential)), LARGEST_ALLOWED_DROP)
      << "potential";
  EXPECT_LE(largestDrop(ordersOf(levelErrors, &Errors::field)), LARGEST_ALLOWED_DROP) << "field";
  EXPECT_LE(largestDrop(ordersOf(levelErrors, &Errors::capacitance)), LARGEST_ALLOWED_DROP)
      << "capacitance";
}

} // namespace
