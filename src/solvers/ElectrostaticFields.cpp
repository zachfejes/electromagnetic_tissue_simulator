#include "ElectrostaticFields.hpp"

#include "LinearTetrahedron.hpp"

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/physics/Tensor3.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"

#include <array>
#include <cstddef>
#include <span>

namespace ets::detail {

void addElementFields(const TetrahedralMesh &mesh, std::span<const Tensor3> permittivity,
                      ElectrostaticSolution &solution) {
  const std::size_t count = mesh.tetrahedra().size();
  solution.electricField.reserve(count);
  solution.displacement.reserve(count);
  double energy = 0.0;
  for (std::size_t index = 0; index < count; ++index) {
    const Tetrahedron &tetrahedron = mesh.tetrahedra()[index];
    std::array<double, 4> potentials{};
    for (std::size_t corner = 0; corner < 4; ++corner) {
      potentials.at(corner) = solution.potential[tetrahedron.nodes.at(corner)];
    }
    const LinearTetrahedron element = linearTetrahedron(mesh, tetrahedron);
    const Vector3 slope = gradient(element, potentials);
    const Vector3 field{-slope.x, -slope.y, -slope.z};
    solution.electricField.push_back(field);
    const Vector3 displacement = times(permittivity[index], field);
    solution.displacement.push_back(displacement);
    energy +=
        0.5 * element.volume *
        ((field.x * displacement.x) + (field.y * displacement.y) + (field.z * displacement.z));
  }
  solution.energy = energy;
}

} // namespace ets::detail
