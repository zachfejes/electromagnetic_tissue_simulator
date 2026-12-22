// The build's Gmsh chain (D-158, D-159): a .geo script meshed by the pinned Gmsh at build
// time, read with readMsh. The validation benchmarks rest on it, so it is checked first on
// the spherical shell they start from: the regions come through with their names and kinds,
// and Gmsh puts the nodes of each sphere on that sphere.

#include "ValidationMeshes.hpp"
#include "ets/core/MshReader.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <string>

namespace {

using ets::Region;
using ets::RegionKind;
using ets::TetrahedralMesh;
using ets::Triangle;
using ets::Vector3;
using ::testing::AllOf;
using ::testing::Field;
using ::testing::UnorderedElementsAre;

// spherical-shell.geo is written in mm.
constexpr double MILLIMETRE = 1e-3; // m
// The shell's radii, as set in spherical-shell.geo.
constexpr double INNER_RADIUS = 1.0 * MILLIMETRE; // m
constexpr double OUTER_RADIUS = 2.0 * MILLIMETRE; // m

// The largest acceptable relative difference between a surface node's distance from the centre
// and its sphere's radius. Gmsh places each surface node on the sphere's exact parametric form,
// and the reader scales coordinates by the length scale, so only rounding separates them.
// Measured: at most 3.3e-16 (outer sphere, 272 nodes) in the .msh file; 1e-14 allows the
// length-scale multiplication and a few more roundings. Also bounds interior nodes.
constexpr double ON_SPHERE_TOLERANCE = 1e-14;

TetrahedralMesh shell() {
  return ets::readMsh(ets::test::VALIDATION_MESH_DIRECTORY / "spherical-shell.msh", MILLIMETRE);
}

double distanceFromCentre(const Vector3 &point) {
  return std::sqrt((point.x * point.x) + (point.y * point.y) + (point.z * point.z));
}

TEST(GmshMesh, ReadsTheShellsVolumeAndBothSphericalSurfaces) {
  const TetrahedralMesh mesh = shell();

  EXPECT_THAT(
      mesh.regions(),
      UnorderedElementsAre(
          AllOf(Field(&Region::name, "dielectric"), Field(&Region::kind, RegionKind::Volume)),
          AllOf(Field(&Region::name, "inner"), Field(&Region::kind, RegionKind::Surface)),
          AllOf(Field(&Region::name, "outer"), Field(&Region::kind, RegionKind::Surface))));
}

TEST(GmshMesh, PutsEveryNodeOfEachSphericalSurfaceOnItsSphere) {
  const TetrahedralMesh mesh = shell();

  for (const Triangle &triangle : mesh.boundaryTriangles()) {
    const std::string &surface = mesh.regions()[triangle.region].name;
    const double radius = surface == "inner" ? INNER_RADIUS : OUTER_RADIUS;
    for (const auto node : triangle.nodes) {
      EXPECT_NEAR(distanceFromCentre(mesh.nodes()[node]), radius, ON_SPHERE_TOLERANCE * radius)
          << surface << " node " << node;
    }
  }
}

TEST(GmshMesh, KeepsEveryNodeWithinTheShell) {
  const TetrahedralMesh mesh = shell();

  for (std::size_t node = 0; node < mesh.nodes().size(); ++node) {
    const double distance = distanceFromCentre(mesh.nodes()[node]);
    EXPECT_GE(distance, INNER_RADIUS * (1.0 - ON_SPHERE_TOLERANCE)) << "node " << node;
    EXPECT_LE(distance, OUTER_RADIUS * (1.0 + ON_SPHERE_TOLERANCE)) << "node " << node;
  }
}

} // namespace
