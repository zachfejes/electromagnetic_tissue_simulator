#pragma once

/// @file
/// @brief Generates tetrahedral meshes of layered boxes.

#include "ets/core/BoxMeshSpec.hpp"
#include "ets/core/TetrahedralMesh.hpp"

namespace ets {

/// @brief Generates a tetrahedral mesh of a box made of flat layers (FR-14).
///
/// Each cell of the grid is split into the 6 tetrahedra of the Kuhn
/// decomposition, which all share the cell's main diagonal, so neighbouring
/// cells match and the mesh is conforming (D-85). Each layer becomes a volume
/// region; the six outer faces become surface regions named `xmin`, `xmax`,
/// `ymin`, `ymax`, `zmin` and `zmax` (D-80). Regions are ordered: layers in
/// stacking order, then the faces in that order.
///
/// Nodes are placed on the grid, then perturbed if `spec.perturbation` is set, then
/// transformed if `spec.transform` is set, so the perturbation is applied in the
/// box's own frame (D-82). The validation rules are listed under `BoxMeshSpec`.
///
/// @param spec The box to generate.
/// @return The mesh, with every invariant of `TetrahedralMesh` satisfied.
/// @throws InvalidArgumentError if the specification is invalid; the message names the field.
[[nodiscard]] TetrahedralMesh generateBoxMesh(const BoxMeshSpec &spec);

} // namespace ets
