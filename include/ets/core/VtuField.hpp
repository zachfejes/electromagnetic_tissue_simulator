#pragma once

/// @file
/// @brief One array of values to write to a `.vtu` file.

#include "ets/core/FieldLocation.hpp"

#include <string>
#include <vector>

namespace ets {

/// @brief One array of values to write to a `.vtu` file (FR-12.1, D-67).
///
/// A complex field is passed as two fields named `<name>_re` and `<name>_im`
/// (FR-12.3). `writeVtu` checks the name, the component count and every value
/// (D-104, D-105).
struct VtuField {
  std::string name;       ///< Array name shown in ParaView; unique, and not `region`.
  FieldLocation location; ///< Whether there is one tuple per node or per tetrahedron.
  int components;         ///< 1 for a scalar, 3 for a vector.
  std::vector<double>
      values; ///< Tuple by tuple (x, y, z of the first item, then the next), in SI units; finite.
};

} // namespace ets
