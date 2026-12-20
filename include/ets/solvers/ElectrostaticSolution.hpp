#pragma once

/// @file
/// @brief The result of an electrostatic solve.

#include <vector>

namespace ets {

/// @brief The result of `solveElectrostatics` (D-139).
struct ElectrostaticSolution {
  /// @brief The electric potential @f$ \varphi @f$ at each node, in V, indexed by `NodeIndex`.
  ///
  /// With first-order elements @f$ \varphi @f$ varies linearly inside each tetrahedron, so these
  /// values define it everywhere in the mesh.
  std::vector<double> potential;
};

} // namespace ets
