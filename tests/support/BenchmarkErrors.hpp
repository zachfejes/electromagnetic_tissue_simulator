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

/// The mesh's mean element size, in m: @f$ h = (|\Omega_h| / N)^{1/3} @f$, the edge of a cube
/// with a tetrahedron's mean volume. It halves when every element is split into eight, so it
/// suits rates on unstructured meshes, whose largest edge says little about the rest.
double meanElementSize(const TetrahedralMesh &mesh);

} // namespace ets::test
