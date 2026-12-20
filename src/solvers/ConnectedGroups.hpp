#pragma once

// Internal: the check that every connected part of a mesh has a fixed node (D-140).

#include "ets/core/TetrahedralMesh.hpp"

#include <optional>
#include <span>

namespace ets::detail {

// Throws InvalidArgumentError unless every connected group of tetrahedra in `mesh` has at least
// one node with a fixed value in `fixed` (indexed by NodeIndex). Tetrahedra are connected when
// they share a node. Without a fixed node, −∇ · (k ∇u) = 0 determines u in that group only up to
// a constant and the matrix is singular. The message names the volume regions of the first such
// group, in mesh order; the group is the one holding the first tetrahedron that has no fixed
// node in its group.
void requireFixedNodeInEveryGroup(const TetrahedralMesh &mesh,
                                  std::span<const std::optional<double>> fixed);

} // namespace ets::detail
