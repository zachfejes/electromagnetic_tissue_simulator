#pragma once

/// @file
/// @brief Where the values of an output field live.

#include <cstdint>

namespace ets {

/// @brief Where the values of an output field live.
enum class FieldLocation : std::uint8_t {
  Point, ///< One tuple per mesh node.
  Cell,  ///< One tuple per tetrahedron.
};

} // namespace ets
