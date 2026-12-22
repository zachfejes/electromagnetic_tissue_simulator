#pragma once

/// @file
/// @brief The fields of an electrostatic solution, ready to write to a `.vtu` file.

#include "ets/core/VtuField.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"

#include <vector>

namespace ets {

/// @brief The potential, electric field and displacement of `solution`, as arrays for `writeVtu`
/// (D-154).
///
/// Returns three fields, in this order:
/// - `potential`: @f$ \varphi @f$ at each node, in V (`FieldLocation::Point`, 1 component);
/// - `electricField`: @f$ \mathbf{E} @f$ in each tetrahedron, in V/m (`FieldLocation::Cell`,
///   3 components);
/// - `displacement`: @f$ \mathbf{D} @f$ in each tetrahedron, in C/m² (`FieldLocation::Cell`,
///   3 components).
///
/// Vectors are written x, y, z of the first tetrahedron, then of the next. The values are copied
/// unchanged. The stored energy is a single number, not a field, so it is not included.
///
/// Nothing is checked here: `writeVtu` checks the value counts against the mesh and rejects
/// non-finite values. For example:
/// @code
/// const ElectrostaticSolution solution = solveElectrostatics(mesh, materials, point, conditions);
/// writeVtu("electrostatics.vtu", mesh, vtuFields(solution));
/// @endcode
///
/// @param solution A solution from `solveElectrostatics` for the mesh that will be written.
/// @return The three fields, ready to pass to `writeVtu` with that mesh.
std::vector<VtuField> vtuFields(const ElectrostaticSolution &solution);

} // namespace ets
