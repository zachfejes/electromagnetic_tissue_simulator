#pragma once

/// @file
/// @brief Specification of a box mesh made of flat layers.

#include "ets/core/Vector3.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ets {

/// @brief A coordinate axis.
enum class Axis : std::uint8_t {
  X, ///< The x axis.
  Y, ///< The y axis.
  Z, ///< The z axis.
};

/// @brief One flat layer of a generated box (D-79).
struct BoxLayer {
  std::string name;    ///< Name of the layer's volume region; unique, not a face name.
  double thickness;    ///< Thickness along the layer axis, in metres; positive.
  std::uint32_t cells; ///< Number of cells across the layer; at least 1.
};

/// @brief Specification of a tetrahedral box mesh made of flat layers (FR-14).
///
/// The box starts at `minCorner`. Its layers are stacked along `layerAxis`, so its
/// extent along that axis is the sum of the layer thicknesses. Along the other
/// two axes, taken in x, y, z order (for `layerAxis = Axis::Z`: x then y), it has
/// one size and one cell count each.
struct BoxMeshSpec {
  Vector3 minCorner;                              ///< Minimum corner, in metres.
  Axis layerAxis;                                 ///< Axis the layers are stacked along.
  std::vector<BoxLayer> layers;                   ///< At least one layer, from `minCorner` upwards.
  std::array<double, 2> crossSectionSize;         ///< Sizes along the other two axes, in metres.
  std::array<std::uint32_t, 2> crossSectionCells; ///< Cell counts along the other two axes.
};

} // namespace ets
