#pragma once

// Mirroring a mesh across a coordinate plane, for proving a symmetry reduction (D-165).

#include "ets/core/TetrahedralMesh.hpp"

#include <cstdint>
#include <string>

namespace ets::test {

/// The coordinate axis normal to a plane through the origin.
enum class PlaneNormal : std::uint8_t {
  X, ///< The plane x = 0.
  Y, ///< The plane y = 0.
  Z, ///< The plane z = 0.
};

/// The mesh together with its mirror image across a coordinate plane.
TetrahedralMesh reflectAcrossPlane(const TetrahedralMesh &mesh, PlaneNormal normal,
                                   const std::string &planeRegion);

} // namespace ets::test
