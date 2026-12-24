#pragma once

// The concentric-spheres benchmark (D-143, D-160): a dielectric of relative permittivity εᵣ
// between a sphere of radius r₁ held at V and a sphere of radius r₂ > r₁ held at 0 V. Its exact
// solution, written from the formulas below and sharing no code with the library, and the
// solve that the per-PR test and the refinement study both make.
//
// In the shell, φ depends on r = |x| alone and satisfies Laplace's equation,
// (1/r²) d/dr (r² dφ/dr) = 0, so φ = A/r + B. The conditions φ(r₁) = V and φ(r₂) = 0 give
//
//   φ(r) = V (1/r − 1/r₂) / (1/r₁ − 1/r₂),
//   E(x) = −∇φ = V / (1/r₁ − 1/r₂) · x / r³,
//   Q    = ∮_{r₁} D · n dA = 4π ε₀ εᵣ V / (1/r₁ − 1/r₂)  on the inner sphere, −Q on the outer,
//   C    = Q / V = 4π ε₀ εᵣ r₁ r₂ / (r₂ − r₁),
//   W    = ½ C V²
//
// (any electromagnetism text, e.g. D. J. Griffiths, Introduction to Electrodynamics, 4th ed.,
// problem 4.21 with εᵣ; Jackson, Classical Electrodynamics, 3rd ed., §1.12). The formulas hold
// for every r > 0, so they can be evaluated anywhere on the polyhedral mesh, whose facets cut
// slightly inside each sphere.

#include "NestedRefinement.hpp"

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"

#include <filesystem>
#include <map>
#include <string>

namespace ets::test::spheres {

/// The meshes are written in mm and read with this length scale, in m.
constexpr double LENGTH_SCALE = 1e-3;
/// Radius of the inner sphere, as in spherical-shell.geo, in m.
constexpr double INNER_RADIUS = 1.0e-3;
/// Radius of the outer sphere, as in spherical-shell.geo, in m.
constexpr double OUTER_RADIUS = 2.0e-3;
/// Relative permittivity of the dielectric: not 1, so a lost εᵣ shows in C, Q and W.
constexpr double RELATIVE_PERMITTIVITY = 4.0;
/// Potential of the inner sphere, in V: not 1, so a lost V shows in φ, E, Q and W.
constexpr double VOLTAGE = 2.5;
/// ε₀, in F/m (CODATA 2022), written here rather than taken from the library so the exact
/// solution shares nothing with the code under test.
constexpr double VACUUM_PERMITTIVITY = 8.8541878188e-12;

/// The exact potential φ(x), in V, at a position in m.
double exactPotential(const Vector3 &position);
/// The exact field E(x), in V/m, at a position in m.
Vector3 exactField(const Vector3 &position);
/// The exact capacitance C = 4π ε₀ εᵣ r₁ r₂ / (r₂ − r₁), in F.
double exactCapacitance();

/// A mesh of the shell and the solution on it.
struct Solved {
  TetrahedralMesh mesh;           ///< The mesh read from the file.
  ElectrostaticSolution solution; ///< "inner" at VOLTAGE, "outer" at 0 V.
};

/// Solves the benchmark on `mesh`, a mesh of spherical-shell.geo in m or one refined from it.
Solved solve(TetrahedralMesh mesh);

/// Reads `meshFile` (a mesh of spherical-shell.geo) and solves the benchmark on it.
Solved solve(const std::filesystem::path &meshFile);

/// The shell's curved surfaces for careful nesting (D-163): "inner" and "outer", each projected
/// onto its exact sphere, of radius INNER_RADIUS or OUTER_RADIUS about the origin, in m.
std::map<std::string, SurfaceProjection> surfaces();

/// How far a solution is from the exact one, each error relative to the size of what it measures.
struct Errors {
  double meanElementSize; ///< h = (|Ω_h| / N)^(1/3), in m.
  double potential;       ///< ‖φ_h − φ‖ / ‖φ‖ in L²(Ω_h).
  double field;           ///< ‖E_h − E‖ / ‖E‖ in L²(Ω_h): the energy-norm error.
  double capacitance;     ///< |Q_h / V − C| / C, with Q_h the inner sphere's charge.
  double nodalPotential;  ///< max_i |φ_i − φ(x_i)| / V.
};

/// The errors of `solved` against the exact solution.
Errors errorsOf(const Solved &solved);

} // namespace ets::test::spheres
