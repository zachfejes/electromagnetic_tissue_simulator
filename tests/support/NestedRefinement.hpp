#pragma once

// Careful nesting for refinement studies (D-163): uniform refinement of a tetrahedral mesh that
// keeps every node and places new boundary nodes on the exact surfaces.

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"

#include <functional>
#include <map>
#include <string>

namespace ets::test {

/// Maps a point (m) onto an exact surface, returning the point on the surface (m).
using SurfaceProjection = std::function<Vector3(const Vector3 &)>;

/// Refines `mesh` once by careful nesting (D-163).
TetrahedralMesh refineNested(const TetrahedralMesh &mesh,
                             const std::map<std::string, SurfaceProjection> &projections);

} // namespace ets::test
