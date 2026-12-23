// The concentric-spheres benchmark on the coarse mesh, on every PR (label `validation`, D-160).
//
// The coarse mesh has elements of up to 0.5 mm across a 1 mm gap, so its errors are a few per
// cent, well short of the asymptotic regime the refinement study tests
// (ConcentricSpheresRefinementTest). What this test adds is speed and a fixed mesh: Gmsh is pinned
// and meshes on one thread (D-159), so each error below is reproducible to rounding, and its bound
// (the measured value plus 10%) catches any change that makes the discretization worse — a lost
// factor, a misread surface, a wrong element integral — on every PR, minutes before the rigorous
// job would.

#include "ConcentricSpheres.hpp"
#include "ElectrostaticTestMeshes.hpp"
#include "ValidationMeshes.hpp"

#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/Tensor3.hpp"
#include "ets/solvers/CapacitanceMatrix.hpp"
#include "ets/solvers/FixedPotential.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <string>
#include <vector>

namespace {

namespace spheres = ets::test::spheres;

spheres::Solved coarse() {
  return spheres::solve(ets::test::VALIDATION_MESH_DIRECTORY / "spherical-shell.msh");
}

// Bounds on the coarse mesh's errors: the measured value (Gmsh 4.15.2, spherical-shell.geo with
// meshSize 0.5) plus 10%. Measured: potential 5.565e-2, field 2.657e-1, capacitance 3.015e-2,
// nodal 3.957e-2.
constexpr double POTENTIAL_ERROR_BOUND = 6.1e-2;
constexpr double FIELD_ERROR_BOUND = 2.9e-1;
constexpr double CAPACITANCE_ERROR_BOUND = 3.3e-2;
constexpr double NODAL_ERROR_BOUND = 4.4e-2;

// The charge balance and W = ½ Q V hold exactly for the exact discrete solution, and to the
// solve's residual for the computed one; the solver guarantees a backward error of at most 1e-10
// (D-144). Measured: 7.0e-16 and 4.4e-16.
constexpr double DISCRETE_IDENTITY_TOLERANCE = 1e-10;

TEST(ConcentricSpheres, PotentialIsCloseToTheExactPotentialInL2) {
  EXPECT_LT(spheres::errorsOf(coarse()).potential, POTENTIAL_ERROR_BOUND);
}

TEST(ConcentricSpheres, FieldIsCloseToTheExactFieldInL2) {
  EXPECT_LT(spheres::errorsOf(coarse()).field, FIELD_ERROR_BOUND);
}

TEST(ConcentricSpheres, NodalPotentialsAreCloseToTheExactPotential) {
  EXPECT_LT(spheres::errorsOf(coarse()).nodalPotential, NODAL_ERROR_BOUND);
}

TEST(ConcentricSpheres, InnerSphereChargeIsTheExactCapacitanceTimesTheVoltage) {
  const spheres::Solved solved = coarse();
  const double exactCharge = spheres::exactCapacitance() * spheres::VOLTAGE;

  EXPECT_NEAR(solved.solution.surfaceCharges.at("inner"), exactCharge,
              CAPACITANCE_ERROR_BOUND * exactCharge);
}

TEST(ConcentricSpheres, ChargesOnTheTwoSpheresBalance) {
  const spheres::Solved solved = coarse();
  const double inner = solved.solution.surfaceCharges.at("inner");

  EXPECT_NEAR(solved.solution.surfaceCharges.at("outer"), -inner,
              DISCRETE_IDENTITY_TOLERANCE * std::abs(inner));
}

TEST(ConcentricSpheres, EnergyIsHalfTheInnerChargeTimesTheVoltage) {
  const spheres::Solved solved = coarse();
  const double halfChargeTimesVoltage =
      0.5 * solved.solution.surfaceCharges.at("inner") * spheres::VOLTAGE;

  EXPECT_NEAR(solved.solution.energy, halfChargeTimesVoltage,
              DISCRETE_IDENTITY_TOLERANCE * halfChargeTimesVoltage);
}

TEST(ConcentricSpheres, EnergyIsHalfTheExactCapacitanceTimesTheVoltageSquared) {
  const double exactEnergy =
      0.5 * spheres::exactCapacitance() * spheres::VOLTAGE * spheres::VOLTAGE;

  EXPECT_NEAR(coarse().solution.energy, exactEnergy, CAPACITANCE_ERROR_BOUND * exactEnergy);
}

TEST(ConcentricSpheres, CapacitanceMatrixGivesTheExactCapacitance) {
  const spheres::Solved solved = coarse();
  const ets::MaterialAssignment materials(
      solved.mesh, {ets::test::dielectric(
                       "dielectric", ets::Tensor3::isotropic(spheres::RELATIVE_PERMITTIVITY))});
  const std::vector<std::string> terminals{"inner"};

  const ets::CapacitanceMatrix matrix =
      ets::capacitanceMatrix(solved.mesh, materials, ets::test::STATIC_POINT, terminals,
                             {{"outer", ets::FixedPotential{.voltage = 0.0}}});

  EXPECT_NEAR(matrix.at("inner", "inner"), spheres::exactCapacitance(),
              CAPACITANCE_ERROR_BOUND * spheres::exactCapacitance());
}

} // namespace
