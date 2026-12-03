#pragma once

/// @file
/// @brief A first-order tetrahedral element.

#include "ets/core/MeshIndex.hpp"

#include <array>

namespace ets {

/// @brief A 4-node tetrahedral element belonging to a volume region.
///
/// Its nodes (a, b, c, d) are positively oriented (D-78):
/// @f[ (\mathbf{b} - \mathbf{a}) \cdot \big( (\mathbf{c} - \mathbf{a}) \times (\mathbf{d} -
/// \mathbf{a}) \big) > 0, @f] and its volume is one sixth of that value.
struct Tetrahedron {
  std::array<NodeIndex, 4> nodes; ///< Corner nodes (a, b, c, d).
  RegionIndex region;             ///< The volume region it belongs to.
};

} // namespace ets
