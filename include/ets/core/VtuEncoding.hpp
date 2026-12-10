#pragma once

/// @file
/// @brief How the arrays of a `.vtu` file are encoded.

#include <cstdint>

namespace ets {

/// @brief How `writeVtu` encodes the arrays of a `.vtu` file (FR-12.4).
enum class VtuEncoding : std::uint8_t {
  Ascii,  ///< Plain text, one tuple per line; values read back exactly (D-106, D-108).
  Binary, ///< Raw appended binary, uncompressed: smaller and much faster to load (D-113, D-114).
};

} // namespace ets
