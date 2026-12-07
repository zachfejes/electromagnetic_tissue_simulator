#include "ets/core/MeshScenarioCheck.hpp"

#include "ets/core/BoxMeshGenerator.hpp"
#include "ets/core/BoxMeshSpec.hpp"
#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/ScenarioMismatchError.hpp"
#include "ets/core/TetrahedralMesh.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

namespace {

using ::testing::AllOf;
using ::testing::ElementsAre;
using ::testing::HasSubstr;
using ::testing::IsEmpty;
using ::testing::Property;
using ::testing::Throws;

// Regions, in mesh order: volumes "copper" and "air", then surfaces "xmin",
// "xmax", "ymin", "ymax", "zmin", "zmax".
ets::TetrahedralMesh twoLayerBox() {
  return ets::generateBoxMesh(ets::BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "copper", .thickness = 0.001, .cells = 1},
                 {.name = "air", .thickness = 0.002, .cells = 1}},
      .crossSectionSize = {0.002, 0.002},
      .crossSectionCells = {1, 1},
      .transform = std::nullopt,
      .perturbation = std::nullopt,
  });
}

const std::vector<std::string> ALL_MATERIALS{"copper", "air"};
const std::vector<std::string> ALL_FACES{"xmin", "xmax", "ymin", "ymax", "zmin", "zmax"};

void check(const std::vector<std::string> &materials, const std::vector<std::string> &boundaries) {
  ets::checkMeshAgainstScenario(twoLayerBox(), materials, boundaries);
}

TEST(MeshScenarioCheckAccepted, AcceptsAScenarioNamingEveryRegionWithTheRightKind) {
  // Not throwing is the behaviour under test: the scenario matches exactly.
  EXPECT_NO_THROW(check(ALL_MATERIALS, ALL_FACES));
}

TEST(MeshScenarioCheckMismatch, ReportsAMissingMaterial) {
  EXPECT_THAT([] { check({"copper", "air", "steel"}, ALL_FACES); },
              Throws<ets::ScenarioMismatchError>(AllOf(
                  Property(&ets::ScenarioMismatchError::missingMaterials, ElementsAre("steel")),
                  Property(&ets::ScenarioMismatchError::missingBoundaries, IsEmpty()),
                  Property(&ets::ScenarioMismatchError::wrongKind, IsEmpty()),
                  Property(&ets::ScenarioMismatchError::unusedRegions, IsEmpty()))));
}

TEST(MeshScenarioCheckMismatch, ReportsAMissingBoundary) {
  std::vector<std::string> boundaries = ALL_FACES;
  boundaries.emplace_back("terminal");

  EXPECT_THAT([&boundaries] { check(ALL_MATERIALS, boundaries); },
              Throws<ets::ScenarioMismatchError>(AllOf(
                  Property(&ets::ScenarioMismatchError::missingMaterials, IsEmpty()),
                  Property(&ets::ScenarioMismatchError::missingBoundaries, ElementsAre("terminal")),
                  Property(&ets::ScenarioMismatchError::wrongKind, IsEmpty()),
                  Property(&ets::ScenarioMismatchError::unusedRegions, IsEmpty()))));
}

TEST(MeshScenarioCheckMismatch, ReportsUnusedVolumesAndSurfacesInMeshOrder) {
  EXPECT_THAT([] { check({"copper"}, {"zmax", "xmin"}); },
              Throws<ets::ScenarioMismatchError>(
                  AllOf(Property(&ets::ScenarioMismatchError::missingMaterials, IsEmpty()),
                        Property(&ets::ScenarioMismatchError::missingBoundaries, IsEmpty()),
                        Property(&ets::ScenarioMismatchError::wrongKind, IsEmpty()),
                        Property(&ets::ScenarioMismatchError::unusedRegions,
                                 ElementsAre("air", "xmax", "ymin", "ymax", "zmin")))));
}

TEST(MeshScenarioCheckMismatch, ReportsNamesOfTheWrongKindInScenarioOrder) {
  // "zmin" is a surface used as a material; "air" a volume used as a boundary.
  EXPECT_THAT([] { check({"copper", "zmin"}, {"xmin", "xmax", "ymin", "ymax", "air", "zmax"}); },
              Throws<ets::ScenarioMismatchError>(AllOf(
                  Property(&ets::ScenarioMismatchError::missingMaterials, IsEmpty()),
                  Property(&ets::ScenarioMismatchError::missingBoundaries, IsEmpty()),
                  Property(&ets::ScenarioMismatchError::wrongKind, ElementsAre("zmin", "air")),
                  Property(&ets::ScenarioMismatchError::unusedRegions, IsEmpty()),
                  Property(&ets::ScenarioMismatchError::what,
                           AllOf(HasSubstr("\"zmin\" is a surface region, not a volume"),
                                 HasSubstr("\"air\" is a volume region, not a surface"))))));
}

TEST(MeshScenarioCheckMismatch, ReportsMissingNamesInScenarioOrder) {
  EXPECT_THAT([] { check({"copper", "air", "zinc", "brass"}, ALL_FACES); },
              Throws<ets::ScenarioMismatchError>(Property(
                  &ets::ScenarioMismatchError::missingMaterials, ElementsAre("zinc", "brass"))));
}

TEST(MeshScenarioCheckMismatch, ReportsEveryKindOfMismatchInOneError) {
  EXPECT_THAT(
      [] { check({"copper", "steel", "xmin"}, {"xmax", "ymin", "ymax", "zmin", "terminal"}); },
      Throws<ets::ScenarioMismatchError>(
          AllOf(Property(&ets::ScenarioMismatchError::missingMaterials, ElementsAre("steel")),
                Property(&ets::ScenarioMismatchError::missingBoundaries, ElementsAre("terminal")),
                Property(&ets::ScenarioMismatchError::wrongKind, ElementsAre("xmin")),
                Property(&ets::ScenarioMismatchError::unusedRegions, ElementsAre("air", "zmax")),
                Property(&ets::ScenarioMismatchError::what,
                         AllOf(HasSubstr("missing materials: \"steel\""),
                               HasSubstr("missing boundaries: \"terminal\""),
                               HasSubstr("unused regions: \"air\", \"zmax\""))))));
}

TEST(MeshScenarioCheckMismatch, SuggestsARegionWhoseNameDiffersOnlyInCase) {
  EXPECT_THAT([] { check({"Copper", "air"}, ALL_FACES); },
              Throws<ets::ScenarioMismatchError>(AllOf(
                  Property(&ets::ScenarioMismatchError::missingMaterials, ElementsAre("Copper")),
                  Property(&ets::ScenarioMismatchError::unusedRegions, ElementsAre("copper")),
                  Property(&ets::ScenarioMismatchError::what,
                           HasSubstr("\"Copper\" (did you mean \"copper\"?)")))));
}

struct DuplicateCase {
  std::string name;
  std::vector<std::string> materials;
  std::vector<std::string> boundaries;
};

class MeshScenarioCheckDuplicateName : public ::testing::TestWithParam<DuplicateCase> {};

TEST_P(MeshScenarioCheckDuplicateName, ThrowsInvalidArgumentErrorNamingIt) {
  const DuplicateCase &duplicate = GetParam();

  EXPECT_THAT(
      [&duplicate] { check(duplicate.materials, duplicate.boundaries); },
      Throws<ets::InvalidArgumentError>(Property(
          &ets::InvalidArgumentError::what, HasSubstr("\"copper\" is listed more than once"))));
}

INSTANTIATE_TEST_SUITE_P(
    MeshScenarioCheck, MeshScenarioCheckDuplicateName,
    ::testing::Values(DuplicateCase{"WithinMaterials", {"copper", "air", "copper"}, ALL_FACES},
                      DuplicateCase{
                          "WithinBoundaries",
                          {"air"},
                          {"xmin", "xmax", "ymin", "ymax", "zmin", "zmax", "copper", "copper"}},
                      DuplicateCase{"AcrossLists",
                                    ALL_MATERIALS,
                                    {"xmin", "xmax", "ymin", "ymax", "zmin", "zmax", "copper"}}),
    [](const auto &paramInfo) { return paramInfo.param.name; });

} // namespace
