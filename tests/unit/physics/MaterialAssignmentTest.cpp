#include "ets/physics/MaterialAssignment.hpp"

#include "ets/core/BoxMeshGenerator.hpp"
#include "ets/core/BoxMeshSpec.hpp"
#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/MeshIndex.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/ScenarioMismatchError.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/physics/Material.hpp"
#include "ets/physics/MaterialProperties.hpp"
#include "ets/physics/OperatingPoint.hpp"
#include "ets/physics/PropertyModel.hpp"
#include "ets/physics/Tensor3.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using ets::Material;
using ets::MaterialAssignment;
using ets::MaterialProperties;
using ets::OperatingPoint;
using ets::PropertyModel;
using ets::Region;
using ets::RegionKind;
using ets::Tensor3;
using ::testing::AllOf;
using ::testing::ElementsAre;
using ::testing::Field;
using ::testing::HasSubstr;
using ::testing::IsEmpty;
using ::testing::Property;
using ::testing::Throws;
using ::testing::ThrowsMessage;

// Two layers stacked along z, "skin" below "bone", plus the six faces xmin … zmax.
ets::TetrahedralMesh twoLayerMesh() {
  return ets::generateBoxMesh(ets::BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "skin", .thickness = 0.001, .cells = 1},
                 {.name = "bone", .thickness = 0.002, .cells = 1}},
      .crossSectionSize = {0.01, 0.01},
      .crossSectionCells = {1, 1},
      .transform = std::nullopt,
      .perturbation = std::nullopt,
  });
}

Material constantMaterial(const std::string &name, double conductivity, double permittivity) {
  return {name, PropertyModel::constant(Tensor3::isotropic(conductivity)),
          PropertyModel::constant(Tensor3::isotropic(permittivity)),
          PropertyModel::constant(Tensor3::isotropic(1.0))};
}

// Matches a region with the given name and kind.
auto regionNamed(const std::string &name, RegionKind kind) {
  return AllOf(Field("name", &Region::name, name), Field("kind", &Region::kind, kind));
}

// Conductivity diag(f, T, 1), so the frequency and temperature used can be read back exactly.
Material operatingPointMaterial(const std::string &name) {
  return {name, PropertyModel::formula([](double frequency, double temperature) {
            return Tensor3{{frequency, 0.0, 0.0, 0.0, temperature, 0.0, 0.0, 0.0, 1.0}};
          }),
          PropertyModel::constant(Tensor3::isotropic(1.0)),
          PropertyModel::constant(Tensor3::isotropic(1.0))};
}

ets::RegionIndex regionOf(const ets::TetrahedralMesh &mesh, const std::string &name) {
  const std::optional<ets::RegionIndex> region = mesh.findRegion(name);
  if (!region.has_value()) {
    throw std::logic_error("test mesh has no region \"" + name + "\"");
  }
  return *region;
}

// A region's properties; throws, failing the test, if the region has none.
const MaterialProperties &propertiesOf(const std::vector<std::optional<MaterialProperties>> &all,
                                       ets::RegionIndex region) {
  const std::optional<MaterialProperties> &entry = all.at(region);
  if (!entry.has_value()) {
    throw std::logic_error("region " + std::to_string(region) + " has no properties");
  }
  return *entry;
}

TEST(MaterialAssignment, GivesEachVolumeRegionItsOwnMaterialsProperties) {
  const ets::TetrahedralMesh mesh = twoLayerMesh();
  // Listed in the opposite order to the regions, so matching by position would show.
  const MaterialAssignment assignment(
      mesh, {constantMaterial("bone", 0.02, 20.0), constantMaterial("skin", 0.1, 1000.0)});

  const std::vector<std::optional<MaterialProperties>> properties =
      assignment.evaluate(OperatingPoint{.frequency = 1000.0, .temperature = 310.0});

  ASSERT_EQ(properties.size(), mesh.regions().size());
  const MaterialProperties &skin = propertiesOf(properties, regionOf(mesh, "skin"));
  const MaterialProperties &bone = propertiesOf(properties, regionOf(mesh, "bone"));
  EXPECT_EQ(skin.conductivity.components, Tensor3::isotropic(0.1).components);
  EXPECT_EQ(skin.relativePermittivity.components, Tensor3::isotropic(1000.0).components);
  EXPECT_EQ(bone.conductivity.components, Tensor3::isotropic(0.02).components);
  EXPECT_EQ(bone.relativePermittivity.components, Tensor3::isotropic(20.0).components);
}

TEST(MaterialAssignment, GivesSurfaceRegionsNoProperties) {
  const ets::TetrahedralMesh mesh = twoLayerMesh();
  const MaterialAssignment assignment(
      mesh, {constantMaterial("skin", 0.1, 1000.0), constantMaterial("bone", 0.02, 20.0)});

  const std::vector<std::optional<MaterialProperties>> properties =
      assignment.evaluate(OperatingPoint{.frequency = 1000.0, .temperature = 310.0});

  ASSERT_EQ(properties.size(), mesh.regions().size());
  for (const std::string face : {"xmin", "xmax", "ymin", "ymax", "zmin", "zmax"}) {
    EXPECT_FALSE(properties[regionOf(mesh, face)].has_value()) << face;
  }
}

TEST(MaterialAssignment, EvaluatesEveryRegionAtTheFrequencyAndDefaultTemperature) {
  const ets::TetrahedralMesh mesh = twoLayerMesh();
  const MaterialAssignment assignment(
      mesh, {operatingPointMaterial("skin"), operatingPointMaterial("bone")});

  const std::vector<std::optional<MaterialProperties>> properties =
      assignment.evaluate(OperatingPoint{.frequency = 2000.0, .temperature = 305.0});

  const Tensor3 expected{{2000.0, 0.0, 0.0, 0.0, 305.0, 0.0, 0.0, 0.0, 1.0}};
  EXPECT_EQ(propertiesOf(properties, regionOf(mesh, "skin")).conductivity.components,
            expected.components);
  EXPECT_EQ(propertiesOf(properties, regionOf(mesh, "bone")).conductivity.components,
            expected.components);
}

TEST(MaterialAssignment, EvaluatesARegionWithItsOwnTemperatureWhenOneIsGiven) {
  const ets::TetrahedralMesh mesh = twoLayerMesh();
  const MaterialAssignment assignment(
      mesh, {operatingPointMaterial("skin"), operatingPointMaterial("bone")});

  const std::vector<std::optional<MaterialProperties>> properties =
      assignment.evaluate(OperatingPoint{
          .frequency = 2000.0, .temperature = 305.0, .regionTemperatures = {{"skin", 312.5}}});

  EXPECT_EQ(propertiesOf(properties, regionOf(mesh, "skin")).conductivity.components,
            (Tensor3{{2000.0, 0.0, 0.0, 0.0, 312.5, 0.0, 0.0, 0.0, 1.0}}.components));
  EXPECT_EQ(propertiesOf(properties, regionOf(mesh, "bone")).conductivity.components,
            (Tensor3{{2000.0, 0.0, 0.0, 0.0, 305.0, 0.0, 0.0, 0.0, 1.0}}.components));
}

TEST(MaterialAssignment, DoesNotNeedTheMeshToOutliveIt) {
  const MaterialAssignment assignment(
      twoLayerMesh(), {operatingPointMaterial("skin"), operatingPointMaterial("bone")});

  const std::vector<std::optional<MaterialProperties>> properties =
      assignment.evaluate(OperatingPoint{
          .frequency = 2000.0, .temperature = 305.0, .regionTemperatures = {{"skin", 312.5}}});

  // The generator is deterministic, so a second mesh has the same region indices.
  EXPECT_EQ(propertiesOf(properties, regionOf(twoLayerMesh(), "skin")).conductivity.components,
            (Tensor3{{2000.0, 0.0, 0.0, 0.0, 312.5, 0.0, 0.0, 0.0, 1.0}}.components));
}

TEST(MaterialAssignment, KeepsTheMeshsRegionsInMeshOrder) {
  const MaterialAssignment assignment(
      twoLayerMesh(), {constantMaterial("bone", 0.02, 12.0), constantMaterial("skin", 0.1, 40.0)});

  EXPECT_THAT(
      assignment.regions(),
      ElementsAre(
          regionNamed("skin", RegionKind::Volume), regionNamed("bone", RegionKind::Volume),
          regionNamed("xmin", RegionKind::Surface), regionNamed("xmax", RegionKind::Surface),
          regionNamed("ymin", RegionKind::Surface), regionNamed("ymax", RegionKind::Surface),
          regionNamed("zmin", RegionKind::Surface), regionNamed("zmax", RegionKind::Surface)));
}

TEST(MaterialAssignmentConstruction, ReportsAMaterialNoRegionHas) {
  const std::vector<Material> materials{constantMaterial("skin", 0.1, 1000.0),
                                        constantMaterial("bone", 0.02, 20.0),
                                        constantMaterial("muscle", 0.3, 5000.0)};

  EXPECT_THAT([&] { MaterialAssignment(twoLayerMesh(), materials); },
              Throws<ets::ScenarioMismatchError>(AllOf(
                  Property(&ets::ScenarioMismatchError::missingMaterials, ElementsAre("muscle")),
                  Property(&ets::ScenarioMismatchError::wrongKind, IsEmpty()),
                  Property(&ets::ScenarioMismatchError::unusedRegions, IsEmpty()),
                  Property(&ets::ScenarioMismatchError::what,
                           HasSubstr("missing materials: \"muscle\"")))));
}

TEST(MaterialAssignmentConstruction, ReportsAVolumeRegionWithNoMaterialButNoSurfaces) {
  const std::vector<Material> materials{constantMaterial("skin", 0.1, 1000.0)};

  EXPECT_THAT([&] { MaterialAssignment(twoLayerMesh(), materials); },
              Throws<ets::ScenarioMismatchError>(AllOf(
                  Property(&ets::ScenarioMismatchError::missingMaterials, IsEmpty()),
                  Property(&ets::ScenarioMismatchError::unusedRegions, ElementsAre("bone")))));
}

TEST(MaterialAssignmentConstruction, ReportsAMaterialNamedAfterASurfaceAsTheWrongKind) {
  const std::vector<Material> materials{constantMaterial("skin", 0.1, 1000.0),
                                        constantMaterial("bone", 0.02, 20.0),
                                        constantMaterial("xmin", 1.0, 1.0)};

  EXPECT_THAT([&] { MaterialAssignment(twoLayerMesh(), materials); },
              Throws<ets::ScenarioMismatchError>(
                  AllOf(Property(&ets::ScenarioMismatchError::wrongKind, ElementsAre("xmin")),
                        Property(&ets::ScenarioMismatchError::missingMaterials, IsEmpty()),
                        Property(&ets::ScenarioMismatchError::unusedRegions, IsEmpty()))));
}

TEST(MaterialAssignmentConstruction, SuggestsARegionWhoseNameDiffersOnlyInCase) {
  const std::vector<Material> materials{constantMaterial("Skin", 0.1, 1000.0),
                                        constantMaterial("bone", 0.02, 20.0)};

  EXPECT_THAT(
      [&] { MaterialAssignment(twoLayerMesh(), materials); },
      Throws<ets::ScenarioMismatchError>(Property(&ets::ScenarioMismatchError::what,
                                                  HasSubstr("\"Skin\" (did you mean \"skin\"?)"))));
}

TEST(MaterialAssignmentConstruction, RejectsAMaterialListedTwice) {
  const std::vector<Material> materials{constantMaterial("skin", 0.1, 1000.0),
                                        constantMaterial("bone", 0.02, 20.0),
                                        constantMaterial("skin", 0.2, 900.0)};

  EXPECT_THAT([&] { MaterialAssignment(twoLayerMesh(), materials); },
              ThrowsMessage<ets::InvalidArgumentError>(
                  HasSubstr("MaterialAssignment: material \"skin\" is listed more than once")));
}

MaterialAssignment twoLayerAssignment() {
  return {twoLayerMesh(), {operatingPointMaterial("skin"), operatingPointMaterial("bone")}};
}

TEST(MaterialAssignmentEvaluation, RejectsATemperatureForANameNoRegionHas) {
  const MaterialAssignment assignment = twoLayerAssignment();
  const OperatingPoint point{
      .frequency = 0.0, .temperature = 310.0, .regionTemperatures = {{"muscle", 312.0}}};

  EXPECT_THAT([&] { (void)assignment.evaluate(point); },
              ThrowsMessage<ets::InvalidArgumentError>(
                  HasSubstr("operating point: temperature given for \"muscle\", which is not a "
                            "volume region of the mesh")));
}

TEST(MaterialAssignmentEvaluation, RejectsATemperatureForASurfaceRegion) {
  const MaterialAssignment assignment = twoLayerAssignment();
  const OperatingPoint point{
      .frequency = 0.0, .temperature = 310.0, .regionTemperatures = {{"zmax", 312.0}}};

  EXPECT_THAT([&] { (void)assignment.evaluate(point); },
              ThrowsMessage<ets::InvalidArgumentError>(
                  HasSubstr("operating point: temperature given for \"zmax\", which is not a "
                            "volume region of the mesh")));
}

TEST(MaterialAssignmentEvaluation, AcceptsZeroHertzForStatics) {
  const ets::TetrahedralMesh mesh = twoLayerMesh();
  const MaterialAssignment assignment(
      mesh, {operatingPointMaterial("skin"), operatingPointMaterial("bone")});

  const std::vector<std::optional<MaterialProperties>> properties =
      assignment.evaluate(OperatingPoint{.frequency = 0.0, .temperature = 310.0});

  EXPECT_EQ(propertiesOf(properties, regionOf(mesh, "skin")).conductivity.components,
            (Tensor3{{0.0, 0.0, 0.0, 0.0, 310.0, 0.0, 0.0, 0.0, 1.0}}.components));
}

struct BadValueCase {
  std::string name;
  double value;
  std::string text; // How the message shows the value.
};

constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();
constexpr double INFINITE = std::numeric_limits<double>::infinity();

class MaterialAssignmentBadFrequency : public ::testing::TestWithParam<BadValueCase> {};

TEST_P(MaterialAssignmentBadFrequency, IsRejectedNamingTheOperatingPoint) {
  const MaterialAssignment assignment = twoLayerAssignment();
  const OperatingPoint point{.frequency = GetParam().value, .temperature = 310.0};

  EXPECT_THAT([&] { (void)assignment.evaluate(point); },
              ThrowsMessage<ets::InvalidArgumentError>(
                  HasSubstr("operating point: frequency must be finite and at least 0 Hz, got " +
                            GetParam().text + " Hz")));
}

INSTANTIATE_TEST_SUITE_P(MaterialAssignmentEvaluation, MaterialAssignmentBadFrequency,
                         ::testing::Values(BadValueCase{"Negative", -1.0, "-1"},
                                           BadValueCase{"NotANumber", NOT_A_NUMBER, "nan"},
                                           BadValueCase{"Infinite", INFINITE, "inf"}),
                         [](const auto &paramInfo) { return paramInfo.param.name; });

class MaterialAssignmentBadTemperature : public ::testing::TestWithParam<BadValueCase> {};

TEST_P(MaterialAssignmentBadTemperature, IsRejectedNamingTheOperatingPoint) {
  const MaterialAssignment assignment = twoLayerAssignment();
  const OperatingPoint point{.frequency = 0.0, .temperature = GetParam().value};

  EXPECT_THAT([&] { (void)assignment.evaluate(point); },
              ThrowsMessage<ets::InvalidArgumentError>(HasSubstr(
                  "operating point: temperature must be finite and greater than 0 K, got " +
                  GetParam().text + " K")));
}

INSTANTIATE_TEST_SUITE_P(MaterialAssignmentEvaluation, MaterialAssignmentBadTemperature,
                         ::testing::Values(BadValueCase{"Zero", 0.0, "0"},
                                           BadValueCase{"Negative", -1.0, "-1"},
                                           BadValueCase{"NotANumber", NOT_A_NUMBER, "nan"},
                                           BadValueCase{"Infinite", INFINITE, "inf"}),
                         [](const auto &paramInfo) { return paramInfo.param.name; });

class MaterialAssignmentBadRegionTemperature : public ::testing::TestWithParam<BadValueCase> {};

TEST_P(MaterialAssignmentBadRegionTemperature, IsRejectedNamingTheRegion) {
  const MaterialAssignment assignment = twoLayerAssignment();
  const OperatingPoint point{
      .frequency = 0.0, .temperature = 310.0, .regionTemperatures = {{"bone", GetParam().value}}};

  EXPECT_THAT([&] { (void)assignment.evaluate(point); },
              ThrowsMessage<ets::InvalidArgumentError>(
                  HasSubstr("operating point: temperature of region \"bone\" must be finite and "
                            "greater than 0 K, got " +
                            GetParam().text + " K")));
}

INSTANTIATE_TEST_SUITE_P(MaterialAssignmentEvaluation, MaterialAssignmentBadRegionTemperature,
                         ::testing::Values(BadValueCase{"Zero", 0.0, "0"},
                                           BadValueCase{"Negative", -1.0, "-1"},
                                           BadValueCase{"NotANumber", NOT_A_NUMBER, "nan"},
                                           BadValueCase{"Infinite", INFINITE, "inf"}),
                         [](const auto &paramInfo) { return paramInfo.param.name; });

} // namespace
