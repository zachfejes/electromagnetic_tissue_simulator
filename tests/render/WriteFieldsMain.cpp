// Writes the files for the ParaView field-reading test (D-155): an electrostatic solve with an
// exact answer, written with vtuFields to an ASCII and a binary .vtu file, which pvbatch then
// reads back and checks against that answer (read_and_check_fields.py).
//
// The problem is the patch test (D-143): a perturbed slab of thickness L = 3 mm, rotated by
// 0.7 rad about the unit axis (1, 2, 2)/3 and shifted by (20, −10, 5) mm, with plates at 1.5 V
// (bottom) and −0.5 V (top) and natural side faces. Its normal n = R e_z has three non-zero
// components. The relative permittivity εᵣ = 2 I + 3 n nᵀ has n as a principal axis (value 5)
// and off-diagonal entries, so the exact solution is φ = 1.5 V − (2 V) h / L, where h is the
// height along n above the shifted origin, E = (2 V / L) n and D = 5 ε₀ E in every tetrahedron.
// read_and_check_fields.py states the same problem independently; keep the two in step.
//
// Usage: ets_write_fields <ascii.vtu> <binary.vtu>

#include "ets/core/BoxMeshGenerator.hpp"
#include "ets/core/BoxMeshSpec.hpp"
#include "ets/core/Error.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/core/VtuEncoding.hpp"
#include "ets/core/VtuWriter.hpp"
#include "ets/physics/Material.hpp"
#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/OperatingPoint.hpp"
#include "ets/physics/PropertyModel.hpp"
#include "ets/physics/Tensor3.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"
#include "ets/solvers/ElectrostaticSolver.hpp"
#include "ets/solvers/ElectrostaticVtuFields.hpp"
#include "ets/solvers/FixedPotential.hpp"
#include "ets/solvers/Natural.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <span>

namespace {

// The rotation axis, a unit vector, and angle (rad) of the slab.
constexpr ets::Vector3 AXIS{1.0 / 3.0, 2.0 / 3.0, 2.0 / 3.0};
constexpr double ANGLE = 0.7;

// The slab's normal n = R e_z, the third column of the rotation by ANGLE about AXIS (Rodrigues'
// formula R = I + sin θ [k]× + (1 − cos θ) [k]×²).
ets::Vector3 slabNormal() {
  const double s = std::sin(ANGLE);
  const double c = 1.0 - std::cos(ANGLE);
  return {(s * AXIS.y) + (c * AXIS.x * AXIS.z), (-s * AXIS.x) + (c * AXIS.y * AXIS.z),
          1.0 - (c * ((AXIS.x * AXIS.x) + (AXIS.y * AXIS.y)))};
}

// εᵣ = 2 I + 3 n nᵀ: principal value 5 along n and 2 across it.
ets::Tensor3 slabPermittivity(const ets::Vector3 &n) {
  const std::array<double, 3> v{n.x, n.y, n.z};
  ets::Tensor3 result{};
  for (std::size_t i = 0; i < 3; ++i) {
    for (std::size_t j = 0; j < 3; ++j) {
      result.components.at((3 * i) + j) = (i == j ? 2.0 : 0.0) + (3.0 * v.at(i) * v.at(j));
    }
  }
  return result;
}

// A 4 mm × 5 mm slab, 3 mm thick, of 3 × 3 × 4 cells (216 tetrahedra, 80 nodes), rotated and
// shifted, with its interior nodes perturbed so the tetrahedra are irregular.
ets::BoxMeshSpec slabSpec() {
  return ets::BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "slab", .thickness = 0.003, .cells = 4}},
      .crossSectionSize = {0.004, 0.005},
      .crossSectionCells = {3, 3},
      .transform = ets::BoxTransform{.rotationAxis = AXIS,
                                     .rotationAngle = ANGLE,
                                     .translation = {0.02, -0.01, 0.005}},
      .perturbation = ets::BoxPerturbation{.fraction = 0.2, .seed = 5},
  };
}

} // namespace

int main(int argc, char **argv) {
  const std::span<char *> arguments(argv, static_cast<std::size_t>(argc));
  if (arguments.size() != 3) {
    std::cerr << "usage: ets_write_fields <ascii.vtu> <binary.vtu>\n";
    return 2;
  }
  try {
    const ets::TetrahedralMesh mesh = ets::generateBoxMesh(slabSpec());
    const ets::Material slab{"slab", ets::PropertyModel::constant(ets::Tensor3::isotropic(0.0)),
                             ets::PropertyModel::constant(slabPermittivity(slabNormal())),
                             ets::PropertyModel::constant(ets::Tensor3::isotropic(1.0))};
    const ets::MaterialAssignment materials(mesh, {slab});
    const ets::ElectrostaticSolution solution = ets::solveElectrostatics(
        mesh, materials, ets::OperatingPoint{.frequency = 0.0, .temperature = 310.0},
        {{"zmin", ets::FixedPotential{.voltage = 1.5}},
         {"zmax", ets::FixedPotential{.voltage = -0.5}},
         {"xmin", ets::Natural{}},
         {"xmax", ets::Natural{}},
         {"ymin", ets::Natural{}},
         {"ymax", ets::Natural{}}});
    ets::writeVtu(arguments[1], mesh, ets::vtuFields(solution), ets::VtuEncoding::Ascii);
    ets::writeVtu(arguments[2], mesh, ets::vtuFields(solution), ets::VtuEncoding::Binary);
  } catch (const ets::Error &error) {
    std::cerr << "ets_write_fields: " << error.what() << '\n';
    return 1;
  }
  return 0;
}
