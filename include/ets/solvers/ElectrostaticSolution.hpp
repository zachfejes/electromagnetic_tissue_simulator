#pragma once

/// @file
/// @brief The result of an electrostatic solve.

#include "ets/core/Vector3.hpp"

#include <map>
#include <string>
#include <vector>

namespace ets {

/// @brief The result of `solveElectrostatics` (D-139).
struct ElectrostaticSolution {
  /// @brief The electric potential @f$ \varphi @f$ at each node, in V, indexed by `NodeIndex`.
  ///
  /// With first-order elements @f$ \varphi @f$ varies linearly inside each tetrahedron, so these
  /// values define it everywhere in the mesh.
  std::vector<double> potential;

  /// @brief The electric field @f$ \mathbf{E} = -\nabla\varphi @f$ in each tetrahedron, in V/m,
  /// indexed like `TetrahedralMesh::tetrahedra()`.
  ///
  /// With first-order elements @f$ \varphi @f$ is linear in each tetrahedron, so
  /// @f$ \mathbf{E} @f$ is constant over it and jumps between tetrahedra. It converges as the
  /// mesh size @f$ h @f$, one order slower than the potential.
  std::vector<Vector3> electricField;

  /// @brief The electric displacement @f$ \mathbf{D} = \varepsilon_0 \varepsilon_r \mathbf{E} @f$
  /// in each tetrahedron, in C/m², indexed like `TetrahedralMesh::tetrahedra()`, with the
  /// tetrahedron's relative permittivity @f$ \varepsilon_r @f$ at the operating point.
  ///
  /// Constant over each tetrahedron, like `electricField`. With an anisotropic
  /// @f$ \varepsilon_r @f$ it need not be parallel to @f$ \mathbf{E} @f$.
  std::vector<Vector3> displacement;

  /// @brief The electrostatic energy stored in the whole mesh, in J:
  /// @f$ W = \tfrac12 \int \mathbf{E} \cdot \mathbf{D}\, dV
  /// = \tfrac12 \sum_e V_e\, \mathbf{E}_e \cdot \mathbf{D}_e @f$, summed over the
  /// tetrahedra @f$ e @f$ with volumes @f$ V_e @f$.
  ///
  /// It converges as @f$ h^2 @f$, like the capacitance.
  ///
  /// This is the electrostatic free energy at the operating point's fixed temperatures: the
  /// reversible work the sources do to charge the system, so @f$ W = \tfrac12 C V^2 @f$ for a
  /// capacitor. It is not the internal energy of the materials. Where @f$ \varepsilon_r @f$
  /// depends on temperature, polarising them also exchanges heat with their surroundings, and the
  /// internal energy density is
  /// @f$ \tfrac12 \varepsilon_0 E^2 (\varepsilon_r + T\, \partial\varepsilon_r / \partial T) @f$
  /// (Landau and Lifshitz, Electrodynamics of Continuous Media, §10 [from memory]). It follows from
  /// the free energy density at fixed D, @f$ f = D^2 / (2 \varepsilon_0 \varepsilon_r) @f$: the
  /// entropy density is @f$ s = -\partial f / \partial T =
  /// D^2 (\partial\varepsilon_r / \partial T) / (2 \varepsilon_0 \varepsilon_r^2) @f$, and
  /// @f$ u = f + T s @f$ with @f$ D = \varepsilon_0 \varepsilon_r E @f$ gives the expression above.
  /// For pure water at 298.15 K,
  /// @f$ \varepsilon_r = 78.38 @f$ and
  /// @f$ T\, \partial\varepsilon_r / \partial T = -107.0 @f$ (from the static permittivity
  /// fit of Ellison, J. Phys. Chem. Ref. Data 36 (2007) 1, eq. 6), so the heat term outweighs
  /// @f$ \tfrac12 \varepsilon_0 \varepsilon_r E^2 @f$ itself: do not use this value for heat or
  /// energy-content bookkeeping (D-153).
  double energy;

  /// @brief The charge on each `FixedPotential` surface, in C, by surface name; `Natural`
  /// surfaces have no entry (D-156).
  ///
  /// The charge is the reaction: the net charge the fixed potential needs to hold, which is
  /// @f$ \oint \mathbf{D} \cdot \mathbf{n}\, dA @f$ over the surface, with @f$ \mathbf{n} @f$
  /// pointing out of the field region, but computed from the volume instead of the surface
  /// (D-141). Each node @f$ i @f$ has the reaction
  /// @f[ r_i = (K\varphi)_i = -\sum_e V_e\, \nabla\lambda_i \cdot \mathbf{D}_e, @f]
  /// summed over the tetrahedra @f$ e @f$ around it, where @f$ \lambda_i @f$ is the node's basis
  /// function; @f$ r_i = 0 @f$ at every node that isn't fixed. A surface's charge is the sum of the
  /// reactions of its nodes. A node on several fixed surfaces, such as one on the edge where two
  /// grounded faces meet, has one reaction, which is shared between them in proportion to their
  /// area around the node: each triangle with that node takes the share
  /// @f$ (A_t/3) / \sum_{t'} (A_{t'}/3) @f$, where @f$ A_t @f$ is the triangle's area and
  /// @f$ t' @f$ runs over the fixed-potential triangles with that node. For a uniform
  /// @f$ \mathbf{D} @f$, each surface then gets exactly @f$ -\mathbf{D} \cdot \mathbf{n} @f$
  /// times its area.
  ///
  /// The charges converge as @f$ h^2 @f$, like `energy`, and they always satisfy
  /// @f$ W = \tfrac12 \sum_s Q_s V_s @f$ over the fixed surfaces @f$ s @f$; with only `Natural`
  /// surfaces besides the fixed ones, they sum to zero.
  std::map<std::string, double> surfaceCharges;
};

} // namespace ets
