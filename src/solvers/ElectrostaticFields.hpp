#pragma once

// Internal: the fields of an electrostatic solution, element by element.

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/physics/Tensor3.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"

#include <span>

namespace ets::detail {

// Appends to `solution.electricField` and `solution.displacement`, which must be empty, the fields
// from `solution.potential`, the potential at each node of `mesh` (V), and `permittivity`, the
// permittivity ε₀εᵣ of each tetrahedron (F/m, indexed like mesh.tetrahedra()). In each tetrahedron
// E = −∇φ = −Σᵢ φᵢ ∇λᵢ (V/m) and D = ε₀εᵣ E (C/m²), both constant over it for first-order elements.
// Sets `solution.energy` to the stored energy W = ½ Σₑ Vₑ Eₑ · Dₑ (J), over the tetrahedra e with
// volumes Vₑ.
void addElementFields(const TetrahedralMesh &mesh, std::span<const Tensor3> permittivity,
                      ElectrostaticSolution &solution);

} // namespace ets::detail
