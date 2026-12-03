#pragma once

/// @file
/// @brief A named region of a mesh: a material volume or a surface.

#include <cstdint>
#include <optional>
#include <string>

namespace ets {

/// @brief Whether a region is made of tetrahedra or of triangles.
enum class RegionKind : std::uint8_t {
  Volume,  ///< A volume made of tetrahedra, such as a material.
  Surface, ///< A surface made of triangles, such as a terminal or a boundary.
};

/// @brief A named region of a mesh (D-35, D-62).
///
/// Volume regions name materials; surface regions name terminals and boundaries.
struct Region {
  std::string name; ///< Unique across all regions of a mesh.
  RegionKind kind;  ///< Whether the region holds tetrahedra or triangles.
  std::optional<int>
      gmshTag; ///< Physical group tag from the `.msh` file; empty for generated meshes.
};

} // namespace ets
