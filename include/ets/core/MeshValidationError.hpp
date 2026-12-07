#pragma once

/// @file
/// @brief The error thrown when a mesh breaks one of its invariants.

#include "ets/core/Error.hpp"
#include "ets/core/FileLocation.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace ets {

/// @brief Thrown when a mesh breaks one of its invariants (D-71, D-76, D-77).
///
/// Besides the message, it identifies which invariant failed and which item
/// broke it, so callers such as the `.msh` reader can map the item back to a
/// location in the file it came from.
class MeshValidationError : public Error {
public:
  /// @brief Which invariant failed, one value per check of `TetrahedralMesh`.
  enum class Reason : std::uint8_t {
    NoTetrahedra,          ///< The mesh has no tetrahedra.
    NodeIndexOutOfRange,   ///< An element refers to a node that doesn't exist.
    RegionIndexOutOfRange, ///< An element refers to a region that doesn't exist.
    RegionKindMismatch,    ///< A tetrahedron in a surface region, or a triangle in a volume region.
    EmptyRegionName,       ///< A region has an empty name.
    InvalidUtf8RegionName, ///< A region name is not valid UTF-8.
    ControlCharacterInRegionName, ///< A region name contains a control character.
    DuplicateRegionName,          ///< Two regions share a name.
    EmptyRegion,                  ///< A region contains no elements.
    NonFiniteCoordinate,          ///< A node coordinate is NaN or infinite.
    UnusedNode,                   ///< A node is used by no tetrahedron.
    TriangleNotOnTetrahedronFace, ///< A triangle matches no face of any tetrahedron.
    InvertedTetrahedron,          ///< A tetrahedron has negative volume.
    DegenerateTetrahedron,        ///< A tetrahedron is flat or nearly flat.
    UngroupedTetrahedron,         ///< In a file: a tetrahedron is in no volume physical group.
    ElementInSeveralGroups,       ///< In a file: an element is in more than one physical group.
    UnnamedGroup,                 ///< In a file: a volume or surface physical group has no name.
  };

  /// @brief The kind of item that broke the invariant.
  enum class Item : std::uint8_t {
    Mesh,        ///< The mesh as a whole.
    Node,        ///< A node.
    Tetrahedron, ///< A tetrahedron.
    Triangle,    ///< A boundary triangle.
    Region,      ///< A region.
  };

  /// @brief Creates the error.
  /// @param reason Which invariant failed.
  /// @param item The kind of item that broke it.
  /// @param index The item's index in its list (0 for `Item::Mesh`).
  /// @param message A description naming the item and what is wrong.
  MeshValidationError(Reason reason, Item item, std::size_t index, const std::string &message);

  /// @brief Creates the error for a mesh read from a file (D-86).
  /// @param reason Which invariant failed.
  /// @param item The kind of item that broke it.
  /// @param index The item's index in its list (0 for `Item::Mesh`).
  /// @param message A description including the file location.
  /// @param location Where in the file the item came from.
  MeshValidationError(Reason reason, Item item, std::size_t index, const std::string &message,
                      FileLocation location);

  /// @return Which invariant failed.
  [[nodiscard]] Reason reason() const noexcept;
  /// @return The kind of item that broke the invariant.
  [[nodiscard]] Item item() const noexcept;
  /// @return The item's index in its list (0 for `Item::Mesh`).
  [[nodiscard]] std::size_t index() const noexcept;
  /// @return Where in the file the item came from, for a mesh read from a file.
  [[nodiscard]] const std::optional<FileLocation> &fileLocation() const noexcept;

private:
  Reason reason_;
  Item item_;
  std::size_t index_;
  std::optional<FileLocation> location_;
};

} // namespace ets
