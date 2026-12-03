#pragma once

/// @file
/// @brief Index types used by the mesh data model (D-62).

#include <cstdint>

namespace ets {

/// @brief Index of a node in `TetrahedralMesh::nodes()`, from 0 to N−1.
using NodeIndex = std::uint32_t;

/// @brief Index of a region in `TetrahedralMesh::regions()`.
using RegionIndex = std::uint32_t;

} // namespace ets
