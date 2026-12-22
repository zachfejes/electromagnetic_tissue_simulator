#pragma once

// Internal: the first-order (linear) tetrahedral element.

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/physics/Tensor3.hpp"

#include <array>

namespace ets::detail {

// The geometry of a first-order tetrahedron with corners (a, b, c, d) = x₀ … x₃.
//
// Its basis functions λᵢ are the barycentric coordinates: linear, 1 at corner i and 0 at the
// others, so their gradients are constant. With edges e₁ = b − a, e₂ = c − a, e₃ = d − a and
// D = e₁ · (e₂ × e₃) = 6V (positive for a positively oriented tetrahedron, D-78):
//
//   ∇λ₁ = (e₂ × e₃) / D,  ∇λ₂ = (e₃ × e₁) / D,  ∇λ₃ = (e₁ × e₂) / D,  ∇λ₀ = −(∇λ₁ + ∇λ₂ + ∇λ₃),
//
// the rows of the inverse of the matrix with columns e₁, e₂, e₃, and λ₀ = 1 − λ₁ − λ₂ − λ₃.
struct LinearTetrahedron {
  double volume;                    // V, in m³.
  std::array<Vector3, 4> gradients; // ∇λᵢ, in 1/m.
};

// The geometry of the tetrahedron with corners `corners` (a, b, c, d), in m, positively oriented.
LinearTetrahedron linearTetrahedron(const std::array<Vector3, 4> &corners);

// The geometry of `tetrahedron`, an element of `mesh`.
LinearTetrahedron linearTetrahedron(const TetrahedralMesh &mesh, const Tetrahedron &tetrahedron);

// k u, for the 3 × 3 tensor k stored row by row.
Vector3 times(const Tensor3 &k, const Vector3 &u);

// The gradient ∇u = Σᵢ uᵢ ∇λᵢ of the linear function with value `values[i]` at corner i, in the
// units of the values per metre. It is constant over the element.
Vector3 gradient(const LinearTetrahedron &element, const std::array<double, 4> &values);

// A 4 × 4 element matrix, by corner.
using ElementMatrix = std::array<std::array<double, 4>, 4>;

// The element matrix of −∇ · (k ∇u) for a coefficient tensor k that is constant over the element:
// Kᵢⱼ = ∫ ∇λᵢ · (k ∇λⱼ) dV = V ∇λᵢᵀ k ∇λⱼ, in the units of k times m. `coefficient` must be
// symmetric, so the element matrix is too (D-138).
ElementMatrix stiffnessMatrix(const LinearTetrahedron &element, const Tensor3 &coefficient);

} // namespace ets::detail
