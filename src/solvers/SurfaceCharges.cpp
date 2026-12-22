#include "SurfaceCharges.hpp"

#include "LinearTetrahedron.hpp"

#include "ets/core/MeshIndex.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"
#include "ets/solvers/FixedPotential.hpp"
#include "ets/solvers/SurfaceCondition.hpp"

#include <cmath>
#include <cstddef>
#include <map>
#include <span>
#include <string>
#include <variant>
#include <vector>

namespace ets::detail {

namespace {

// The reaction (Kφ)ᵢ at each node, in C: rᵢ = Σₑ Vₑ ∇λᵢ · (ε ∇φ)ₑ = −Σₑ Vₑ ∇λᵢ · Dₑ.
std::vector<double> nodalReactions(const TetrahedralMesh &mesh,
                                   const ElectrostaticSolution &solution) {
  std::vector<double> reactions(mesh.nodes().size(), 0.0);
  for (std::size_t index = 0; index < mesh.tetrahedra().size(); ++index) {
    const Tetrahedron &tetrahedron = mesh.tetrahedra()[index];
    const LinearTetrahedron element = linearTetrahedron(mesh, tetrahedron);
    const Vector3 &d = solution.displacement[index];
    for (std::size_t corner = 0; corner < 4; ++corner) {
      const Vector3 &g = element.gradients.at(corner);
      reactions[tetrahedron.nodes.at(corner)] -=
          element.volume * ((g.x * d.x) + (g.y * d.y) + (g.z * d.z));
    }
  }
  return reactions;
}

// The area of `triangle`, in m²: half the length of the cross product of two of its edges.
double triangleArea(const TetrahedralMesh &mesh, const Triangle &triangle) {
  const Vector3 &a = mesh.nodes()[triangle.nodes[0]];
  const Vector3 &b = mesh.nodes()[triangle.nodes[1]];
  const Vector3 &c = mesh.nodes()[triangle.nodes[2]];
  const Vector3 u{b.x - a.x, b.y - a.y, b.z - a.z};
  const Vector3 v{c.x - a.x, c.y - a.y, c.z - a.z};
  const Vector3 n{(u.y * v.z) - (u.z * v.y), (u.z * v.x) - (u.x * v.z), (u.x * v.y) - (u.y * v.x)};
  return 0.5 * std::sqrt((n.x * n.x) + (n.y * n.y) + (n.z * n.z));
}

} // namespace

std::map<std::string, double>
surfaceCharges(const TetrahedralMesh &mesh,
               const std::map<std::string, SurfaceCondition> &conditions,
               const ElectrostaticSolution &solution) {
  std::map<std::string, double> charges;
  for (const auto &[name, condition] : conditions) {
    if (std::holds_alternative<FixedPotential>(condition)) {
      charges[name] = 0.0;
    }
  }
  // Each fixed-potential triangle's surface and area, and each node's total area of fixed
  // triangles. A node's tributary area on a triangle is a third of the triangle's area, so the
  // share below, (Aₜ/3) / Σₜ′ (Aₜ′/3), is the same with whole areas.
  const std::span<const Triangle> triangles = mesh.boundaryTriangles();
  std::vector<double *> surfaceCharge(triangles.size(), nullptr);
  std::vector<double> area(triangles.size(), 0.0);
  std::vector<double> nodeArea(mesh.nodes().size(), 0.0);
  for (std::size_t index = 0; index < triangles.size(); ++index) {
    const auto found = charges.find(mesh.regions()[triangles[index].region].name);
    if (found == charges.end()) {
      continue;
    }
    surfaceCharge[index] = &found->second;
    area[index] = triangleArea(mesh, triangles[index]);
    for (const NodeIndex node : triangles[index].nodes) {
      nodeArea[node] += area[index];
    }
  }
  // Each fixed triangle takes, from each of its nodes, the share of the node's reaction that its
  // area is of the node's total.
  const std::vector<double> reactions = nodalReactions(mesh, solution);
  for (std::size_t index = 0; index < triangles.size(); ++index) {
    if (surfaceCharge[index] == nullptr) {
      continue;
    }
    for (const NodeIndex node : triangles[index].nodes) {
      *surfaceCharge[index] += reactions[node] * area[index] / nodeArea[node];
    }
  }
  return charges;
}

} // namespace ets::detail
