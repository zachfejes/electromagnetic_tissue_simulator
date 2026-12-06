#pragma once

/// @file
/// @brief A location in an input file, for error messages.

#include <cstdint>
#include <filesystem>
#include <optional>

namespace ets {

/// @brief Where in an input file something was found (D-86).
struct FileLocation {
  std::filesystem::path path;        ///< The file.
  std::optional<std::uint64_t> line; ///< 1-based line number, for text files.
  std::optional<std::uint64_t>
      gmshTag; ///< Gmsh tag of the node, element or physical group, if any.
};

} // namespace ets
