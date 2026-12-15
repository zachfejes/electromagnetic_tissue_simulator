// Writes the mesh for the end-to-end rendering test (D-116, D-118): a three-layer
// box, generated and written to a binary .vtu file that ParaView then renders.
//
// Usage: ets_render_box <output.vtu>

#include "ets/core/BoxMeshGenerator.hpp"
#include "ets/core/BoxMeshSpec.hpp"
#include "ets/core/Error.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/VtuEncoding.hpp"
#include "ets/core/VtuField.hpp"
#include "ets/core/VtuWriter.hpp"

#include <cstddef>
#include <filesystem>
#include <iostream>
#include <optional>
#include <span>
#include <vector>

namespace {

// A 20 mm × 20 mm box of three tissue-like layers stacked along z, 10 mm in all.
ets::BoxMeshSpec renderBoxSpec() {
  return ets::BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "muscle", .thickness = 0.005, .cells = 4},
                 {.name = "fat", .thickness = 0.003, .cells = 3},
                 {.name = "skin", .thickness = 0.002, .cells = 2}},
      .crossSectionSize = {0.02, 0.02},
      .crossSectionCells = {6, 6},
      .transform = std::nullopt,
      .perturbation = std::nullopt,
  };
}

} // namespace

int main(int argc, char **argv) {
  const std::span<char *> arguments(argv, static_cast<std::size_t>(argc));
  if (arguments.size() != 2) {
    std::cerr << "usage: ets_render_box <output.vtu>\n";
    return 2;
  }
  try {
    const ets::TetrahedralMesh mesh = ets::generateBoxMesh(renderBoxSpec());
    const std::vector<ets::VtuField> fields;
    ets::writeVtu(arguments[1], mesh, fields, ets::VtuEncoding::Binary);
  } catch (const ets::Error &error) {
    std::cerr << "ets_render_box: " << error.what() << '\n';
    return 1;
  }
  return 0;
}
