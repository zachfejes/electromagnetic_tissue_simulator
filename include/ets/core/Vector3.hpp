#pragma once

/// @file
/// @brief A point or vector in 3D space.

namespace ets {

/// @brief A point or vector in 3D Cartesian space.
///
/// When it holds a position, each component is in metres (NFR-9).
struct Vector3 {
  double x; ///< x component.
  double y; ///< y component.
  double z; ///< z component.
};

} // namespace ets
