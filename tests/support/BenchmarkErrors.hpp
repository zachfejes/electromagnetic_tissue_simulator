#pragma once

// Test-only error measures for the validation benchmarks (D-160): how far a solution on a mesh is
// from an exact solution, how big the mesh's elements are, and how fast an error falls as the
// mesh is refined. They need an exact solution, which only tests have, so they live here and not
// in the library.

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"

#include <functional>
#include <span>

namespace ets::test {

/// A scalar function of position (position in m).
using ScalarFunction = std::function<double(const Vector3 &)>;
/// A vector function of position (position in m).
using VectorFunction = std::function<Vector3(const Vector3 &)>;

/// The L² norm of `function` over the mesh, @f$ (\int_\Omega f^2\, dV)^{1/2} @f$, in the
/// function's unit times m^(3/2). Integrated on each tetrahedron with the degree-5
/// Grundmann–Möller rule.
double l2Norm(const TetrahedralMesh &mesh, const ScalarFunction &function);

/// The L² norm of a vector function over the mesh, @f$ (\int_\Omega |\mathbf{f}|^2\, dV)^{1/2}
/// @f$, integrated like the scalar one.
double l2Norm(const TetrahedralMesh &mesh, const VectorFunction &function);

/// The L² error of a first-order potential, @f$ \| \varphi_h - \varphi \|_{L^2(\Omega)} @f$,
/// in V·m^(3/2): @f$ \varphi_h @f$ is linear in each tetrahedron through `nodalValues`
/// (indexed by node), and @f$ \varphi @f$ is `exact`. Throws `std::invalid_argument` unless there
/// is one value per node.
double potentialL2Error(const TetrahedralMesh &mesh, std::span<const double> nodalValues,
                        const ScalarFunction &exact);

/// The L² error of an element-wise constant field, @f$ \| \mathbf{E}_h - \mathbf{E}
/// \|_{L^2(\Omega)} @f$: `elementValues` holds @f$ \mathbf{E}_h @f$ in each tetrahedron (indexed
/// like `TetrahedralMesh::tetrahedra()`), `exact` is @f$ \mathbf{E} @f$. For
/// @f$ \mathbf{E} = -\nabla\varphi @f$ this is the energy-norm error (up to
/// @f$ \sqrt{\varepsilon} @f$). Throws `std::invalid_argument` unless there is one value per
/// tetrahedron.
double fieldL2Error(const TetrahedralMesh &mesh, std::span<const Vector3> elementValues,
                    const VectorFunction &exact);

/// The largest nodal error, @f$ \max_i |\varphi_i - \varphi(\mathbf{x}_i)| @f$. Throws
/// `std::invalid_argument` unless there is one value per node.
double maxNodalError(const TetrahedralMesh &mesh, std::span<const double> nodalValues,
                     const ScalarFunction &exact);

/// The mesh's mean element size, in m: @f$ h = (|\Omega_h| / N)^{1/3} @f$, the edge of a cube
/// with a tetrahedron's mean volume. It halves when every element is split into eight, so it
/// suits rates on unstructured meshes, whose largest edge says little about the rest.
double meanElementSize(const TetrahedralMesh &mesh);

/// The observed order of convergence between two meshes,
/// @f$ p = \ln(e_c / e_f) / \ln(h_c / h_f) @f$. Throws `std::invalid_argument` unless both
/// errors and both sizes are positive and finite and the sizes differ.
double observedOrder(double coarseError, double fineError, double coarseSize, double fineSize);

} // namespace ets::test
