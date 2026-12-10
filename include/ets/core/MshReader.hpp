#pragma once

/// @file
/// @brief Reading Gmsh `.msh` version 4.1 files.

#include "ets/core/TetrahedralMesh.hpp"

#include <filesystem>

namespace ets {

/// @brief Reads a Gmsh `.msh` version 4.1 file into a validated mesh (FR-11).
///
/// Reads 4-node tetrahedra and 3-node triangles; point and line elements, and
/// physical groups on points and lines, are ignored (D-54, D-87). Each named
/// volume or surface physical group becomes a region, in the order of the
/// `$PhysicalNames` section; tetrahedra must each be in exactly one volume group,
/// and triangles in no group are ignored (D-63). Nodes are renumbered in
/// ascending Gmsh tag order, keeping only those used by tetrahedra (D-91).
///
/// The file must be ASCII (D-112); lines may end in LF or CRLF (D-89). It must
/// contain the `$MeshFormat`, `$PhysicalNames`, `$Entities`, `$Nodes` and
/// `$Elements` sections; other sections are skipped. A file is rejected with
/// `MeshFormatError` if, among other things:
/// - it is binary, or its version is not 4.1;
/// - it has a `$PartitionedEntities` or `$Periodic` section (D-55);
/// - a node or element tag appears twice, or an element uses a node not in `$Nodes`;
/// - it has an element type other than 1-node points, 2-node lines, 3-node triangles
///   and 4-node tetrahedra (so higher-order elements are rejected);
/// - an element block refers to an entity not in `$Entities`.
///
/// A volume or surface physical group with no name in `$PhysicalNames` throws
/// `MeshValidationError` with reason `UnnamedGroup`; an element in more than one
/// group, `ElementInSeveralGroups`; a tetrahedron in no volume group,
/// `UngroupedTetrahedron`.
///
/// @param path The file to read.
/// @param lengthScale Multiplies every coordinate, so the stored mesh is in metres;
///        for example 1e-3 for a file in millimetres (D-56). Positive and finite.
/// @return The mesh, satisfying every invariant of `TetrahedralMesh`.
/// @throws FileError if the file can't be opened or read.
/// @throws InvalidArgumentError if `lengthScale` is not positive and finite.
/// @throws MeshFormatError if the file is malformed or uses an unsupported feature.
/// @throws MeshValidationError if the mesh breaks a rule; its `fileLocation()`
///         says where in the file (D-86).
[[nodiscard]] TetrahedralMesh readMsh(const std::filesystem::path &path, double lengthScale = 1.0);

} // namespace ets
