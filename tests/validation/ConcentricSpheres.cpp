#include "ConcentricSpheres.hpp"

#include "BenchmarkErrors.hpp"
#include "ElectrostaticTestMeshes.hpp"

#include "ets/core/MshReader.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/Tensor3.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"
#include "ets/solvers/ElectrostaticSolver.hpp"
#include "ets/solvers/FixedPotential.hpp"

#include <cmath>
#include <filesystem>
#include <numbers>
#include <utility>

namespace ets::test::spheres {

namespace {

// V / (1/r₁ − 1/r₂), in V·m: the A of φ = A/r + B.
double strength() { return VOLTAGE / ((1.0 / INNER_RADIUS) - (1.0 / OUTER_RADIUS)); }

double radius(const Vector3 &position) {
  return std::sqrt((position.x * position.x) + (position.y * position.y) +
                   (position.z * position.z));
}

} // namespace

double exactPotential(const Vector3 &position) {
  return strength() * ((1.0 / radius(position)) - (1.0 / OUTER_RADIUS));
}

Vector3 exactField(const Vector3 &position) {
  const double r = radius(position);
  const double scale = strength() / (r * r * r);
  return {scale * position.x, scale * position.y, scale * position.z};
}

double exactCapacitance() {
  return 4.0 * std::numbers::pi * VACUUM_PERMITTIVITY * RELATIVE_PERMITTIVITY * INNER_RADIUS *
         OUTER_RADIUS / (OUTER_RADIUS - INNER_RADIUS);
}

Solved solve(const std::filesystem::path &meshFile) {
  TetrahedralMesh mesh = readMsh(meshFile, LENGTH_SCALE);
  const MaterialAssignment materials(
      mesh, {dielectric("dielectric", Tensor3::isotropic(RELATIVE_PERMITTIVITY))});
  ElectrostaticSolution solution = solveElectrostatics(
      mesh, materials, STATIC_POINT,
      {{"inner", FixedPotential{.voltage = VOLTAGE}}, {"outer", FixedPotential{.voltage = 0.0}}});
  return {std::move(mesh), std::move(solution)};
}

Errors errorsOf(const Solved &solved) {
  const TetrahedralMesh &mesh = solved.mesh;
  const ElectrostaticSolution &solution = solved.solution;
  return {
      .meanElementSize = meanElementSize(mesh),
      .potential = potentialL2Error(mesh, solution.potential, exactPotential) /
                   l2Norm(mesh, ScalarFunction(exactPotential)),
      .field = fieldL2Error(mesh, solution.electricField, exactField) /
               l2Norm(mesh, VectorFunction(exactField)),
      .capacitance =
          std::abs((solution.surfaceCharges.at("inner") / VOLTAGE) - exactCapacitance()) /
          exactCapacitance(),
      .nodalPotential = maxNodalError(mesh, solution.potential, exactPotential) / VOLTAGE,
  };
}

} // namespace ets::test::spheres
