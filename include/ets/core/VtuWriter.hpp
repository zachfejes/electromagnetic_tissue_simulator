#pragma once

/// @file
/// @brief Writing meshes and fields to VTK XML UnstructuredGrid (`.vtu`) files.

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/VtuEncoding.hpp"
#include "ets/core/VtuField.hpp"

#include <filesystem>
#include <span>

namespace ets {

/// @brief Writes a mesh and fields to a VTK XML UnstructuredGrid file, for ParaView (FR-12).
///
/// The file holds the mesh's nodes (coordinates in metres) and its tetrahedra;
/// boundary triangles are not written (D-102). Each tetrahedron's region is
/// written as a cell array `region` that numbers the volume regions 0…V−1 in
/// mesh order, and their names are stored in the file as `region_names` (D-103).
///
/// In `VtuEncoding::Binary`, every array is written as raw little-endian bytes in
/// the file's appended data, each block preceded by its UInt64 byte count; values
/// are copied exactly, as in ASCII (D-113, D-114).
///
/// Every argument is checked before the file is opened, so a rejected call leaves
/// an existing file untouched (D-109). It throws `InvalidArgumentError` if:
/// - the path doesn't end in exactly `.vtu`, lowercase (D-110);
/// - a field's name is empty, is not valid UTF-8, contains a control character,
///   is `region`, or repeats an earlier field's name (D-104);
/// - a field's component count is not 1 or 3;
/// - a field's value count is not its item count (nodes or tetrahedra) times its
///   component count;
/// - a field value is NaN or infinite (D-105).
///
/// Fields are checked in order, and within a field in the order above; the first
/// problem is reported.
///
/// @param path The file to write; must end in exactly `.vtu`. An existing file is overwritten.
/// @param mesh The mesh to write.
/// @param fields The arrays to write with it, in this order.
/// @param encoding How to encode the arrays: ASCII text (the default) or raw binary.
/// @throws InvalidArgumentError if an argument is invalid, before the file is opened; the
///         message names the argument, for example `fields[2].name` (D-104 to D-110).
/// @throws FileError if the file can't be opened or written (D-109).
void writeVtu(const std::filesystem::path &path, const TetrahedralMesh &mesh,
              std::span<const VtuField> fields, VtuEncoding encoding = VtuEncoding::Ascii);

} // namespace ets
