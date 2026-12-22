#include "ets/solvers/ElectrostaticVtuFields.hpp"

#include "ets/core/FieldLocation.hpp"
#include "ets/core/VtuField.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <vector>

namespace {

using ets::ElectrostaticSolution;
using ets::FieldLocation;
using ets::VtuField;
using ::testing::ElementsAre;
using ::testing::SizeIs;

// A solution for a mesh of three nodes and two tetrahedra (only the counts matter here), with
// a different value in every slot, so a value written to the wrong place shows.
ElectrostaticSolution distinctSolution() {
  return {.potential = {1.5, -0.25, 3.0},
          .electricField = {{10.0, 20.0, 30.0}, {-40.0, 50.0, -60.0}},
          .displacement = {{1e-9, 2e-9, 3e-9}, {-4e-9, 5e-9, -6e-9}},
          .energy = 7e-12,
          .surfaceCharges = {}};
}

TEST(ElectrostaticVtuFields, WritesThePotentialAsAScalarAtEachNode) {
  const std::vector<VtuField> fields = ets::vtuFields(distinctSolution());

  ASSERT_THAT(fields, SizeIs(::testing::Ge(1U)));
  const VtuField &potential = fields[0];
  EXPECT_EQ(potential.name, "potential");
  EXPECT_EQ(potential.location, FieldLocation::Point);
  EXPECT_EQ(potential.components, 1);
  EXPECT_THAT(potential.values, ElementsAre(1.5, -0.25, 3.0));
}

TEST(ElectrostaticVtuFields, WritesTheElectricFieldAsAVectorInEachTetrahedron) {
  const std::vector<VtuField> fields = ets::vtuFields(distinctSolution());

  ASSERT_THAT(fields, SizeIs(::testing::Ge(2U)));
  const VtuField &field = fields[1];
  EXPECT_EQ(field.name, "electricField");
  EXPECT_EQ(field.location, FieldLocation::Cell);
  EXPECT_EQ(field.components, 3);
  EXPECT_THAT(field.values, ElementsAre(10.0, 20.0, 30.0, -40.0, 50.0, -60.0));
}

TEST(ElectrostaticVtuFields, WritesTheDisplacementAsAVectorInEachTetrahedron) {
  const std::vector<VtuField> fields = ets::vtuFields(distinctSolution());

  ASSERT_THAT(fields, SizeIs(3U));
  const VtuField &displacement = fields[2];
  EXPECT_EQ(displacement.name, "displacement");
  EXPECT_EQ(displacement.location, FieldLocation::Cell);
  EXPECT_EQ(displacement.components, 3);
  EXPECT_THAT(displacement.values, ElementsAre(1e-9, 2e-9, 3e-9, -4e-9, 5e-9, -6e-9));
}

} // namespace
