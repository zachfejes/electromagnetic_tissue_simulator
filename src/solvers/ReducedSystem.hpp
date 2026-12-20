#pragma once

// Internal: assembly of −∇ · (k ∇u) = 0 with fixed nodes eliminated.

#include "ets/core/MeshIndex.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/physics/Tensor3.hpp"

#include <Eigen/SparseCore>

#include <optional>
#include <span>
#include <vector>

namespace ets::detail {

// The linear system K_ff u_f = b_f for the free (not fixed) nodes.
//
// The global matrix K is the sum of the element matrices (LinearTetrahedron.hpp). Splitting the
// nodes into free (f) and fixed (c) ones, the rows of K u = 0 for the free nodes read
// K_ff u_f + K_fc u_c = 0, so b_f = −K_fc u_c: the fixed values move to the right-hand side and
// their own rows are dropped (a Dirichlet condition).
struct ReducedSystem {
  Eigen::SparseMatrix<double> matrix; // K_ff, symmetric; both triangles are stored.
  Eigen::VectorXd rightHandSide;      // b_f.
  std::vector<NodeIndex> freeNodes;   // The node of each unknown, in node order.
};

// Assembles the reduced system on `mesh`, with the coefficient tensor of each tetrahedron in
// `coefficients` (indexed like mesh.tetrahedra(), each symmetric; D-138) and the fixed value of
// each node in `fixed` (indexed by NodeIndex; no value for a free node).
ReducedSystem assembleReducedSystem(const TetrahedralMesh &mesh,
                                    std::span<const Tensor3> coefficients,
                                    std::span<const std::optional<double>> fixed);

} // namespace ets::detail
