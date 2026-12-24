// The coaxial section benchmark on the coarse mesh, on every PR (label `validation`, D-160).
//
// As for the spheres, the coarse mesh's errors are a few per cent and each bound is the measured
// value plus 10%, a regression check that Gmsh's fixed mesh (D-159) makes reproducible. What this
// benchmark adds is a second curved geometry, with a logarithmic potential, and natural end caps
// that must leave the section exactly two-dimensional (D-63, D-152).

#include "CoaxialCylinders.hpp"
#include "ValidationMeshes.hpp"

#include "ElectrostaticTestMeshes.hpp"

#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/Tensor3.hpp"
#include "ets/solvers/CapacitanceMatrix.hpp"
#include "ets/solvers/FixedPotential.hpp"
#include "ets/solvers/Natural.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <string>
#include <vector>

namespace {

namespace coax = ets::test::coax;

coax::Solved coarse() {
  return coax::solve(ets::test::VALIDATION_MESH_DIRECTORY / "coaxial-section.msh");
}

// Bounds on the coarse mesh's errors: the measured value (Gmsh 4.15.2, coaxial-section.geo with
// meshSize 0.5) plus 10%, rounded up. Measured: potential 2.925e-2, field 1.600e-1,
// capacitance 1.084e-2, nodal 3.625e-2.
constexpr double POTENTIAL_ERROR_BOUND = 3.3e-2;
constexpr double FIELD_ERROR_BOUND = 1.8e-1;
constexpr double CAPACITANCE_ERROR_BOUND = 1.2e-2;
constexpr double NODAL_ERROR_BOUND = 4.0e-2;

// The charge balance and W = ½ Q V hold exactly for the exact discrete solution, and to the
// solve's residual for the computed one; the solver guarantees a backward error of at most 1e-10
// (D-144). Measured: 1.2e-15 and 6.6e-16.
constexpr double DISCRETE_IDENTITY_TOLERANCE = 1e-10;

TEST(CoaxialCylinders, PotentialIsCloseToTheExactPotentialInL2) {
  EXPECT_LT(coax::errorsOf(coarse()).potential, POTENTIAL_ERROR_BOUND);
}

TEST(CoaxialCylinders, FieldIsCloseToTheExactFieldInL2) {
  EXPECT_LT(coax::errorsOf(coarse()).field, FIELD_ERROR_BOUND);
}

TEST(CoaxialCylinders, NodalPotentialsAreCloseToTheExactPotential) {
  EXPECT_LT(coax::errorsOf(coarse()).nodalPotential, NODAL_ERROR_BOUND);
}

TEST(CoaxialCylinders, InnerCylinderChargeIsTheExactCapacitanceTimesTheVoltage) {
  const double exactCharge = coax::exactCapacitance() * coax::VOLTAGE;

  EXPECT_NEAR(coarse().solution.surfaceCharges.at("inner"), exactCharge,
              CAPACITANCE_ERROR_BOUND * exactCharge);
}

TEST(CoaxialCylinders, ChargesOnTheTwoCylindersBalance) {
  const coax::Solved solved = coarse();
  const double inner = solved.solution.surfaceCharges.at("inner");

  EXPECT_NEAR(solved.solution.surfaceCharges.at("outer"), -inner,
              DISCRETE_IDENTITY_TOLERANCE * std::abs(inner));
}

TEST(CoaxialCylinders, EnergyIsHalfTheInnerChargeTimesTheVoltage) {
  const coax::Solved solved = coarse();
  const double halfChargeTimesVoltage =
      0.5 * solved.solution.surfaceCharges.at("inner") * coax::VOLTAGE;

  EXPECT_NEAR(solved.solution.energy, halfChargeTimesVoltage,
              DISCRETE_IDENTITY_TOLERANCE * halfChargeTimesVoltage);
}

TEST(CoaxialCylinders, EnergyIsHalfTheExactCapacitanceTimesTheVoltageSquared) {
  const double exactEnergy = 0.5 * coax::exactCapacitance() * coax::VOLTAGE * coax::VOLTAGE;

  EXPECT_NEAR(coarse().solution.energy, exactEnergy, CAPACITANCE_ERROR_BOUND * exactEnergy);
}

TEST(CoaxialCylinders, CapacitanceMatrixGivesTheExactCapacitance) {
  const coax::Solved solved = coarse();
  const ets::MaterialAssignment materials(
      solved.mesh,
      {ets::test::dielectric("dielectric", ets::Tensor3::isotropic(coax::RELATIVE_PERMITTIVITY))});
  const std::vector<std::string> terminals{"inner"};

  const ets::CapacitanceMatrix matrix = ets::capacitanceMatrix(
      solved.mesh, materials, ets::test::STATIC_POINT, terminals,
      {{"outer", ets::FixedPotential{.voltage = 0.0}}, {"ends", ets::Natural{}}});

  EXPECT_NEAR(matrix.at("inner", "inner"), coax::exactCapacitance(),
              CAPACITANCE_ERROR_BOUND * coax::exactCapacitance());
}

} // namespace
