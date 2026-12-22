#pragma once

/// @file
/// @brief The result of an electrostatic solve.

#include "ets/core/Vector3.hpp"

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
  /// (Landau and Lifshitz, Electrodynamics of Continuous Media, §10). For water near 298 K,
  /// @f$ T\, \partial\varepsilon_r / \partial T \approx -107 @f$ against
  /// @f$ \varepsilon_r \approx 78 @f$, so the difference is not small: do not use this value for
  /// heat or energy-content bookkeeping (D-153).
  double energy;
};

} // namespace ets
