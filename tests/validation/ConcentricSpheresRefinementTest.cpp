// The concentric-spheres refinement study (label `rigorous`, D-160): the benchmark solved on four
// meshes of spherical-shell.geo, with largest edges of 0.5, 0.25, 0.125 and 0.0625 mm, and its
// errors checked to fall at the rates first-order elements guarantee.
//
// Theory (Ciarlet, The Finite Element Method for Elliptic Problems, §3.2; Strang and Berger, "The
// change in solution due to change in domain", 1971, for the polyhedral approximation of the
// curved surfaces, which costs O(h²) too): with first-order tetrahedra and a smooth solution,
// ‖φ_h − φ‖_L² = O(h²), ‖E_h − E‖_L² = O(h) and the energy, hence C = 2W/V², has error O(h²).
// The observed order between two meshes is p = ln(e_c / e_f) / ln(h_c / h_f), with h the mean
// element size.
//
// The coarser pairs are not yet asymptotic: 0.5 mm elements put two or three elements across the
// 1 mm gap, and the measured orders there are 1.2 and 1.8 for the potential. So the rates are
// required of the finest pair, the one nearest the asymptotic regime, and every refinement is
// required to lower every error. Each rate must reach its theoretical order less 10%.
//
// The finest mesh has 99 000 nodes; its solve takes about 6 minutes in the Debug build, within the
// rigorous job's 60-minute budget (D-52). The study solves once per mesh and takes the capacitance
// from that solve's charge, Q/V; ConcentricSpheresTest checks capacitanceMatrix on the coarse
// mesh.

#include "BenchmarkErrors.hpp"
#include "ConcentricSpheres.hpp"
#include "ValidationMeshes.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

namespace {

namespace spheres = ets::test::spheres;
using ets::test::observedOrder;

// The meshes, coarsest first: the build's own coarse mesh, then the refinement levels the
// ConcentricSpheres.Mesh.* fixture tests make.
const std::array<std::string, 4> MESH_FILES{"spherical-shell.msh", "spherical-shell-h0.25.msh",
                                            "spherical-shell-h0.125.msh",
                                            "spherical-shell-h0.0625.msh"};

// Theoretical orders less 10% (see the file comment).
constexpr double SECOND_ORDER_LOWER_BOUND = 1.8;
constexpr double FIRST_ORDER_LOWER_BOUND = 0.9;

class ConcentricSpheresRefinement : public ::testing::Test {
protected:
  // Solved once for the whole suite: the finest solve takes minutes.
  static void SetUpTestSuite() {
    levelErrors.clear();
    for (const std::string &file : MESH_FILES) {
      levelErrors.push_back(
          spheres::errorsOf(spheres::solve(ets::test::VALIDATION_MESH_DIRECTORY / file)));
    }
    std::cout << "h (m), potential, field, capacitance, nodal potential (relative errors)\n";
    for (const spheres::Errors &level : levelErrors) {
      std::cout << level.meanElementSize << ", " << level.potential << ", " << level.field << ", "
                << level.capacitance << ", " << level.nodalPotential << '\n';
    }
  }

  static void TearDownTestSuite() { levelErrors.clear(); }

  // The observed order of `measure` between the two finest meshes.
  static double finestOrder(double spheres::Errors::*measure) {
    const spheres::Errors &coarser = levelErrors.at(levelErrors.size() - 2);
    const spheres::Errors &finest = levelErrors.back();
    const double order = observedOrder(coarser.*measure, finest.*measure, coarser.meanElementSize,
                                       finest.meanElementSize);
    std::cout << "observed order on the finest pair: " << order << '\n';
    return order;
  }

  // The errors on each mesh, coarsest first.
  static inline std::vector<spheres::Errors> levelErrors;
};

TEST_F(ConcentricSpheresRefinement, EveryRefinementLowersEveryError) {
  for (std::size_t level = 1; level < levelErrors.size(); ++level) {
    const spheres::Errors &coarser = levelErrors.at(level - 1);
    const spheres::Errors &finer = levelErrors.at(level);
    EXPECT_LT(finer.meanElementSize, coarser.meanElementSize) << MESH_FILES.at(level);
    EXPECT_LT(finer.potential, coarser.potential) << MESH_FILES.at(level);
    EXPECT_LT(finer.field, coarser.field) << MESH_FILES.at(level);
    EXPECT_LT(finer.capacitance, coarser.capacitance) << MESH_FILES.at(level);
    EXPECT_LT(finer.nodalPotential, coarser.nodalPotential) << MESH_FILES.at(level);
  }
}

TEST_F(ConcentricSpheresRefinement, PotentialConvergesAtSecondOrderInL2) {
  EXPECT_GE(finestOrder(&spheres::Errors::potential), SECOND_ORDER_LOWER_BOUND);
}

TEST_F(ConcentricSpheresRefinement, FieldConvergesAtFirstOrderInL2) {
  EXPECT_GE(finestOrder(&spheres::Errors::field), FIRST_ORDER_LOWER_BOUND);
}

TEST_F(ConcentricSpheresRefinement, CapacitanceConvergesAtSecondOrder) {
  EXPECT_GE(finestOrder(&spheres::Errors::capacitance), SECOND_ORDER_LOWER_BOUND);
}

} // namespace
