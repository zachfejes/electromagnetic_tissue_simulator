#include "SpherePair.hpp"

#include "ElectrostaticTestMeshes.hpp"
#include "NestedRefinement.hpp"
#include "SurfaceProjections.hpp"

#include "ets/core/MshReader.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/Tensor3.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"
#include "ets/solvers/ElectrostaticSolver.hpp"
#include "ets/solvers/FixedPotential.hpp"
#include "ets/solvers/Natural.hpp"
#include "ets/solvers/SurfaceCondition.hpp"

#include <cmath>
#include <filesystem>
#include <map>
#include <numbers>
#include <stdexcept>
#include <string>
#include <utility>

namespace ets::test::pair {

namespace {

// Terms of the capacitance series: they fall as e^(−nU), with U = acosh 7 ≈ 2.6 here, so 60
// terms are far below rounding.
constexpr int SERIES_TERMS = 60;

} // namespace

double exactCapacitance() {
  const double a = SPHERE_RADIUS;
  const double b = SPHERE_RADIUS;
  const double c = CENTRE_SEPARATION;
  const double u = std::acosh(((c * c) - (a * a) - (b * b)) / (2.0 * a * b));
  double selfSum = 0.0;
  double mutualSum = 0.0;
  for (int n = 0; n < SERIES_TERMS; ++n) {
    selfSum += 1.0 / ((a * std::sinh(n * u)) + (b * std::sinh((n + 1) * u)));
    if (n > 0) {
      mutualSum += 1.0 / std::sinh(n * u);
    }
  }
  const double self = a * b * std::sinh(u) * selfSum;            // C_aa, in m (Gaussian)
  const double mutual = -(a * b / c) * std::sinh(u) * mutualSum; // C_ab, in m (Gaussian)
  return 4.0 * std::numbers::pi * VACUUM_PERMITTIVITY * (self - mutual) / 2.0;
}

Solved solve(TetrahedralMesh mesh, Walls walls) {
  const MaterialAssignment materials(mesh, {dielectric("air", Tensor3::isotropic(1.0))});
  const SurfaceCondition wallCondition = walls == Walls::Grounded
                                             ? SurfaceCondition{FixedPotential{.voltage = 0.0}}
                                             : SurfaceCondition{Natural{}};
  // Every surface the octant or its reflections can have.
  const std::map<std::string, SurfaceCondition> known{
      {"sphere", FixedPotential{.voltage = VOLTAGE / 2.0}},
      {"sphere-mirror", FixedPotential{.voltage = -VOLTAGE / 2.0}},
      {"midplane", FixedPotential{.voltage = 0.0}},
      {"symmetry-y", Natural{}},
      {"symmetry-z", Natural{}},
      {"outer", wallCondition}};
  std::map<std::string, SurfaceCondition> conditions;
  for (const Region &region : mesh.regions()) {
    if (region.kind == RegionKind::Surface) {
      const auto condition = known.find(region.name);
      if (condition == known.end()) {
        throw std::invalid_argument("pair::solve: unexpected surface region \"" + region.name +
                                    "\"");
      }
      conditions.insert(*condition);
    }
  }
  ElectrostaticSolution solution = solveElectrostatics(mesh, materials, STATIC_POINT, conditions);
  return {std::move(mesh), std::move(solution)};
}

Solved solve(const std::filesystem::path &meshFile, Walls walls) {
  return solve(readMsh(meshFile, LENGTH_SCALE), walls);
}

double capacitanceOf(const Solved &octant) {
  return SPHERE_COPIES * octant.solution.surfaceCharges.at("sphere") / VOLTAGE;
}

std::map<std::string, SurfaceProjection> surfaces() {
  return {{"sphere",
           projectOntoSphere({.x = CENTRE_SEPARATION / 2.0, .y = 0.0, .z = 0.0}, SPHERE_RADIUS)}};
}

} // namespace ets::test::pair
