#pragma once

// Mirroring a mesh across a coordinate plane, for proving a symmetry reduction (D-165, D-167): a
// test solves the reduced mesh and the full mesh made from it by reflection, whose first nodes
// are the reduced mesh's own, and compares them node by node.

#include "ets/core/TetrahedralMesh.hpp"

#include <cstdint>
#include <map>
#include <string>

namespace ets::test {

/// The coordinate axis normal to a plane through the origin.
enum class PlaneNormal : std::uint8_t {
  X, ///< The plane x = 0.
  Y, ///< The plane y = 0.
  Z, ///< The plane z = 0.
};

/// The mesh together with its mirror image across the plane `normal` = 0, the reflection
/// @f$ x \to -x @f$ (or y, or z).
///
/// The nodes of `planeRegion`'s triangles are the plane's: they are shared by the mesh and its
/// mirror. Every node keeps its index and position; each node off the plane gets a mirror node,
/// appended in node order. Each tetrahedron keeps its place and gains a mirror in its own region,
/// with two corners swapped, since a reflection reverses orientation. Each triangle of another
/// surface region gains a mirror in its region. `planeRegion` itself is removed, with its
/// triangles, which end up inside the mirrored mesh (the mesh rejects an empty region), and the
/// regions after it move down by one index.
///
/// `mirrorRegionNames` gives some regions' mirrored copies a region of their own: the mirrored
/// elements of each region named as a key go into a new region of the same kind, with the mapped
/// name, added after the others, while the originals keep their region. An antisymmetric
/// reduction needs this: across the mid-plane between two electrodes at opposite voltages, the
/// mirror electrode is a different terminal, held at the opposite voltage (slice 5d).
///
/// A node counts as on the plane when its distance from it is at most 1e-9 of the mesh's largest
/// coordinate, since Gmsh writes nodes on a coordinate plane about 1e-16 of the model's size off
/// it.
///
/// @param mesh The mesh to mirror, in m, lying on one side of the plane.
/// @param normal Which coordinate plane through the origin to mirror across.
/// @param planeRegion The surface region of `mesh` that lies on the plane.
/// @param mirrorRegionNames Names for the mirrored copies of some regions, by original name;
///   empty by default, when every mirrored element stays in its own region.
/// @return The mirrored mesh, twice the volume of `mesh`.
/// @throws std::invalid_argument If `mesh` has no region `planeRegion`, if it is a volume, if
///   one of its nodes is off the plane, or if the rest of the mesh does not lie strictly on one
///   side of the plane (nodes on both sides, or a node on the plane but on no triangle of
///   `planeRegion`), since the mirror image would then overlap the mesh or duplicate a node; or if
///   `mirrorRegionNames` names a region the mesh does not have or the plane region, or gives a
///   name already used by a region or given twice.
TetrahedralMesh
reflectAcrossPlane(const TetrahedralMesh &mesh, PlaneNormal normal, const std::string &planeRegion,
                   const std::map<std::string, std::string> &mirrorRegionNames = {});

} // namespace ets::test
