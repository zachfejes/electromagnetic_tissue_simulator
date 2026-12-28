// The two-sphere example (D-173): two conducting spheres of different sizes in a grounded box,
// solved end to end with the library.
//
//   ets_example_two_spheres MESH.msh OUTPUT_DIRECTORY
//
// MESH.msh is a mesh of two-spheres.geo (lengths in mm). The program computes the spheres'
// capacitance matrix and writes it to OUTPUT_DIRECTORY/capacitance.csv.

#include "ets/core/MshReader.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/physics/Material.hpp"
#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/OperatingPoint.hpp"
#include "ets/solvers/CapacitanceMatrix.hpp"
#include "ets/solvers/FixedPotential.hpp"
#include "ets/solvers/SurfaceCondition.hpp"

#include <array>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <string>

namespace {

// The mesh's lengths are in mm; the library works in m.
constexpr double MM = 1e-3;

void run(const std::filesystem::path &meshFile, const std::filesystem::path &output) {
  using namespace ets;

  // The mesh, with its regions named in two-spheres.geo: the volume "air", and the surfaces
  // "large-sphere", "small-sphere" and "box".
  const TetrahedralMesh mesh = readMsh(meshFile, MM);

  // The material of each volume region: air, taken as vacuum (relative permittivity 1). A
  // static solve takes the operating point's frequency as 0 Hz; vacuum doesn't depend on the
  // temperature.
  const MaterialAssignment materials(mesh, {Material::vacuum("air")});
  const OperatingPoint statics{.frequency = 0.0, .temperature = 293.15};

  // The capacitance matrix C, with Q_i = Σ_j C_ij V_j: one solve per sphere, at 1 V with the
  // other sphere at 0 V, and the box grounded throughout.
  const std::array<std::string, 2> spheres{"large-sphere", "small-sphere"};
  const std::map<std::string, SurfaceCondition> box{{"box", FixedPotential{.voltage = 0.0}}};
  const CapacitanceMatrix capacitance =
      capacitanceMatrix(mesh, materials, statics, spheres, box);

  std::filesystem::create_directories(output);
  std::ofstream csv(output / "capacitance.csv");
  csv.precision(10);
  csv << "# The two-sphere example's capacitance matrix, in F: row i, column j is C_ij\n";
  csv << "terminal," << spheres[0] << ',' << spheres[1] << '\n';
  std::cout << "Capacitance matrix (F):\n";
  for (const std::string &row : spheres) {
    csv << row;
    std::cout << "  " << row << ':';
    for (const std::string &column : spheres) {
      csv << ',' << capacitance.at(row, column);
      std::cout << ' ' << capacitance.at(row, column);
    }
    csv << '\n';
    std::cout << '\n';
  }
}

} // namespace

int main(int argc, char *argv[]) {
  if (argc != 3) {
    return 2;
  }
  try {
    run(argv[1], argv[2]);
  } catch (const std::exception &error) {
    std::cerr << "ets_example_two_spheres: " << error.what() << '\n';
    return 1;
  }
  return 0;
}
