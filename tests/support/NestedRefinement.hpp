#pragma once

// Careful nesting for refinement studies (D-163): uniform refinement of a tetrahedral mesh that
// keeps every node, splits every element into similar children, and places new boundary nodes on
// the exact surfaces. docs/careful-nesting.md explains the method, why refinement studies need
// it, and how it compares with independent meshes and Gmsh's own refinement.

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"

#include <functional>
#include <map>
#include <string>

namespace ets::test {

/// Maps a point (m) onto an exact surface, returning the point on the surface (m). Called with
/// the midpoint of a mesh edge that lies on the surface's faceted approximation.
using SurfaceProjection = std::function<Vector3(const Vector3 &)>;

/// Refines `mesh` once by careful nesting (D-163), giving about 8 times as many tetrahedra and
/// half the mean element size.
///
/// - Every node keeps its index and position. Each edge gets one new node at its midpoint,
///   @f$ \mathbf m_{ij} = (\mathbf x_i + \mathbf x_j)/2 @f$, shared by every element around it.
/// - A new node on an edge of a triangle in a surface region named in `projections` moves to
///   @f$ P(\mathbf m_{ij}) @f$, that region's projection of the midpoint. Only edges of the
///   region's own triangles move: an edge whose ends lie on the surface but which crosses the
///   volume stays straight. A curved interface must therefore be a surface region.
/// - Each tetrahedron becomes its four corner tetrahedra and four around the inner octahedron's
///   shortest diagonal, all in its region and with its orientation.
/// - Each boundary triangle becomes four triangles in its region.
///
/// @param mesh The mesh to refine; its regions are kept unchanged.
/// @param projections Projections onto exact surfaces, by surface-region name.
/// @return The refined mesh, built through the `TetrahedralMesh` constructor.
/// @throws std::invalid_argument if `projections` names a region the mesh lacks or a volume
///   region, or if an edge lies on two projected surfaces (its new node can't go on both).
/// @throws MeshValidationError if a projection turns an element inside out
///   (`InvertedTetrahedron`) or flattens it (`DegenerateTetrahedron`), or returns a non-finite
///   point (`NonFiniteCoordinate`).
TetrahedralMesh refineNested(const TetrahedralMesh &mesh,
                             const std::map<std::string, SurfaceProjection> &projections);

} // namespace ets::test
