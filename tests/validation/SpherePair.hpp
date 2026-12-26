#pragma once

// The sphere pair benchmark (D-169): two equal conducting spheres in open space, held at +V/2 and
// -V/2, and the box that stands in for open space around them, its outer walls grounded or
// natural (D-34). Its exact capacitance, written from the formulas below and sharing no code with
// the library, and the solve that the per-PR test and the refinement study both make.
//
// **The exact capacitance.** Two spheres of radii a and b, centres c apart, have the capacitance
// coefficients (Maxwell, Treatise, 1891, §173; Smythe, Static and Dynamic Electricity, 1950,
// §5.08 [both secondary, via Lekner]; as given by J. Lekner, Electrostatics of two charged
// conducting spheres, Proc. R. Soc. A 468 (2012), doi:10.1098/rspa.2012.0133, eqs 1.4 and 1.5
// [partly read: the first six PDF pages, which hold them], in Gaussian units, where they have the
// dimension of length; in SI each is multiplied by 4π ε₀)
//
//   C_aa = a b sinh U Σ_{n≥0} [a sinh nU + b sinh (n+1)U]⁻¹,
//   C_ab = −(a b / c) sinh U Σ_{n≥1} [sinh nU]⁻¹,     cosh U = (c² − a² − b²) / (2 a b),
//
// with Q_a = C_aa V_a + C_ab V_b (Jackson, Classical Electrodynamics, 3rd ed., eq. 1.61, p. 43).
// For equal spheres at V_a = V/2 and V_b = −V/2 the charges are ±Q with Q = (C_aa − C_ab) V/2, and
// the pair's capacitance, the charge on one over the potential difference (Jackson, §1.11), is
//
//   C = Q / V = 4π ε₀ (C_aa − C_ab) / 2.
//
// This agrees to 2e-13 with two independent calculations: the classical series for a sphere above
// a grounded plane (the mid-plane, below) and an iterated method of images.
//
// **The bracket (D-34, D-169).** A box with grounded walls gives a capacitance at least the open
// space value C, and one with natural walls at most C. With the spheres' potentials fixed, the
// field minimizes the energy W = ½ ∫ ε |∇φ|² among potentials taking those values on them
// (Dirichlet's principle; Jackson §1.12, eqs 1.63 to 1.66), and C = 2W/V². Grounded walls: the
// box's solution, extended by φ = 0 outside it, is a candidate for the open-space problem, so its
// energy is at least the open-space minimum. Natural walls: the box's solution minimizes the
// energy over the box with no condition on the walls, the natural condition D · n = 0 being what
// that minimum satisfies there (Jackson eqs 1.67 to 1.69); the open-space solution restricted to
// the box is a candidate, so the box's energy is at most the open-space energy within the box,
// which is at most its total. The bracket holds for each box's exact solution; first-order
// elements overestimate every energy (a conforming finite element solution minimizes the energy
// over a subspace), so the study removes the discretization error before comparing. The two
// spheres carry opposite charges, so their far field is a dipole's, falling as r⁻³; the energy
// outside a box of side L, and with it the width of the bracket, falls as L⁻³.
//
// **The octant (D-165).** The geometry, materials and box are unchanged by the reflections y → −y
// and z → −z, each of which maps each sphere onto itself: the solution is unique, so it is even
// in y and z, its derivative across y = 0 and z = 0 is zero, and those planes are natural. The
// reflection x → −x maps each sphere onto the other, at the opposite voltage: the potential
// −φ(−x, y, z) satisfies every condition φ does, so by uniqueness φ is odd in x, and an odd
// function is zero where x = 0: the mid-plane is held at 0 V. The octant x, y, z ≥ 0 holds a
// quarter of the +V/2 sphere's surface, so its sphere charge is Q/4, and C = 4 Q_octant / V.
// SpherePairTest checks the discrete equivalence against the full pair made from the octant by
// reflection, with the mirror sphere renamed and held at −V/2.

#include "NestedRefinement.hpp"

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>

namespace ets::test::pair {

/// The meshes are written in mm and read with this length scale, in m.
constexpr double LENGTH_SCALE = 1e-3;
/// The spheres' radius a, as in sphere-pair-octant.geo, in m.
constexpr double SPHERE_RADIUS = 1.0e-3;
/// The distance c between the spheres' centres, as in sphere-pair-octant.geo, in m.
constexpr double CENTRE_SEPARATION = 4.0e-3;
/// The potential difference V between the spheres, in V: the octant's sphere is at V/2, its
/// mirror at −V/2. Not 1, so a lost V shows in C.
constexpr double VOLTAGE = 2.5;
/// ε₀, in F/m (CODATA 2022 [from memory]), written here rather than taken from the library so the
/// exact solution shares nothing with the code under test.
constexpr double VACUUM_PERMITTIVITY = 8.8541878188e-12;
/// The full pair has this many copies of the octant's sphere surface (D-165 (b)).
constexpr double SPHERE_COPIES = 4.0;
/// The full pair is this many copies of the octant.
constexpr double OCTANTS = 8.0;

/// The kind of outer wall the box has.
enum class Walls : std::uint8_t {
  Grounded, ///< Held at 0 V: the capacitance is at least the open-space value.
  Natural,  ///< D · n = 0: the capacitance is at most the open-space value.
};

/// The exact capacitance of the pair in open space, C = 4π ε₀ (C_aa − C_ab) / 2, in F.
double exactCapacitance();

/// A mesh of the pair, or of a part of it, and the solution on it.
struct Solved {
  TetrahedralMesh mesh;           ///< The mesh.
  ElectrostaticSolution solution; ///< "sphere" at V/2, "sphere-mirror" at −V/2, and so on.
};

/// Solves the benchmark on `mesh`, a mesh of sphere-pair-octant.geo in m, one refined from it, or
/// one reflected from it, whose surface regions are any of "sphere" (V/2), "sphere-mirror"
/// (−V/2), "midplane" (0 V), "symmetry-y" and "symmetry-z" (natural) and "outer" (as `walls`).
/// @throws std::invalid_argument for any other surface region.
Solved solve(TetrahedralMesh mesh, Walls walls);

/// Reads `meshFile` (a mesh of sphere-pair-octant.geo) and solves the benchmark on it.
Solved solve(const std::filesystem::path &meshFile, Walls walls);

/// The pair's capacitance from a solve on the octant: SPHERE_COPIES times the octant's sphere
/// charge, over VOLTAGE, in F.
double capacitanceOf(const Solved &octant);

/// The octant's curved surface for careful nesting (D-163): "sphere", projected onto the sphere
/// of radius SPHERE_RADIUS about (CENTRE_SEPARATION / 2, 0, 0), in m. The planes are flat, and
/// the projection keeps a point on y = 0 or z = 0 there.
std::map<std::string, SurfaceProjection> surfaces();

} // namespace ets::test::pair
