#pragma once

/// @file
/// @brief A first-order triangular surface element.

#include "ets/core/MeshIndex.hpp"

#include <array>

namespace ets {

/// @brief A 3-node triangle belonging to a surface region.
///
/// It is a face of at least one tetrahedron of the mesh: on the outer boundary,
/// or on an interface between regions.
struct Triangle {
  std::array<NodeIndex, 3> nodes; ///< Corner nodes.
  RegionIndex region;             ///< The surface region it belongs to.
};

} // namespace ets
