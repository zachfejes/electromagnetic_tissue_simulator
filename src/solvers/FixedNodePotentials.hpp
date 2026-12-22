#pragma once

// Internal: which nodes a solve holds at a fixed potential.

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/solvers/SurfaceCondition.hpp"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace ets::detail {

// The fixed potential of each node, in V, indexed by NodeIndex: the voltage of the FixedPotential
// surface the node lies on, or no value for a node on none (Natural surfaces fix nothing). Every
// surface region of `mesh` must have a condition in `conditions`. A node on several surfaces is
// allowed if they all have the same voltage; otherwise InvalidArgumentError names the node, its
// position and two of the surfaces with their voltages.
std::vector<std::optional<double>>
fixedNodePotentials(const TetrahedralMesh &mesh,
                    const std::map<std::string, SurfaceCondition> &conditions);

} // namespace ets::detail
