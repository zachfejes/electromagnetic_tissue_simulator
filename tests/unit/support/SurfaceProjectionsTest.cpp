// Projections onto exact surfaces for careful nesting (D-163), checked on points whose
// projections can be written out.

#include "SurfaceProjections.hpp"

#include "NestedRefinement.hpp"

#include "ets/core/Vector3.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>

namespace {

using ets::Vector3;
using ets::test::projectOntoCylinder;
using ets::test::projectOntoSphere;

// The projections take a square root and a few products of numbers of order 1, so rounding
// leaves them within a few units in the last place (about 1e-15) of the exact values.
constexpr double ROUNDING_TOLERANCE = 1e-14;

void expectNear(const Vector3 &actual, const Vector3 &expected) {
  EXPECT_NEAR(actual.x, expected.x, ROUNDING_TOLERANCE);
  EXPECT_NEAR(actual.y, expected.y, ROUNDING_TOLERANCE);
  EXPECT_NEAR(actual.z, expected.z, ROUNDING_TOLERANCE);
}

struct ProjectionCase {
  const char *name;
  Vector3 point;
  Vector3 expected;
};

std::string caseName(const ::testing::TestParamInfo<ProjectionCase> &testCase) {
  return testCase.param.name;
}

// A sphere of radius 2 m about (1, 2, 3) m.
const Vector3 SPHERE_CENTRE{1.0, 2.0, 3.0};
constexpr double SPHERE_RADIUS = 2.0;

class ProjectOntoSphere : public ::testing::TestWithParam<ProjectionCase> {};

TEST_P(ProjectOntoSphere, MovesAPointAlongItsRayFromTheCentreToTheSphere) {
  const ProjectionCase &input = GetParam();

  expectNear(projectOntoSphere(SPHERE_CENTRE, SPHERE_RADIUS)(input.point), input.expected);
}

INSTANTIATE_TEST_SUITE_P(
    Cases, ProjectOntoSphere,
    ::testing::Values(
        // 5 m from the centre along (0.6, 0.8, 0): to the centre plus 2 × (0.6, 0.8, 0).
        ProjectionCase{"Outside", {4.0, 6.0, 3.0}, {2.2, 3.6, 3.0}},
        // 0.5 m from the centre along (0, 0, -1): to the centre plus 2 × (0, 0, -1).
        ProjectionCase{"Inside", {1.0, 2.0, 2.5}, {1.0, 2.0, 1.0}}),
    caseName);

TEST(ProjectOntoSphere, RejectsItsCentreWhichHasNoDirection) {
  const ets::test::SurfaceProjection projection = projectOntoSphere(SPHERE_CENTRE, SPHERE_RADIUS);
  const Vector3 centre{1.0, 2.0, 3.0};

  EXPECT_THROW(static_cast<void>(projection(centre)), std::invalid_argument);
}

struct CylinderProjectionCase {
  const char *name;
  Vector3 axisPoint;
  Vector3 axisDirection;
  double radius;
  Vector3 point;
  Vector3 expected;
};

class ProjectOntoCylinder : public ::testing::TestWithParam<CylinderProjectionCase> {};

TEST_P(ProjectOntoCylinder, MovesAPointAtRightAnglesToTheAxisOntoTheCylinder) {
  const CylinderProjectionCase &input = GetParam();

  expectNear(projectOntoCylinder(input.axisPoint, input.axisDirection, input.radius)(input.point),
             input.expected);
}

// √2, the radius of the tilted cylinder, in m.
constexpr double ROOT_TWO = std::numbers::sqrt2;

INSTANTIATE_TEST_SUITE_P(
    Cases, ProjectOntoCylinder,
    ::testing::Values(
        // Axis through (1, 0, 0) along z (given as (0, 0, 2), not unit length), radius 3: the
        // offset (0.3, 0.4, 5) keeps its axial part 5 and its radial part (0.3, 0.4) grows to
        // (1.8, 2.4).
        CylinderProjectionCase{
            "AlongZ", {1.0, 0.0, 0.0}, {0.0, 0.0, 2.0}, 3.0, {1.3, 0.4, 5.0}, {2.8, 2.4, 5.0}},
        // Axis through the origin along (1, 1, 0), radius √2: (3, 1, 4) has axial part (2, 2, 0)
        // and radial part (1, −1, 4), of length 3√2, which shrinks to (1, −1, 4) / 3.
        CylinderProjectionCase{"Tilted",
                               {0.0, 0.0, 0.0},
                               {1.0, 1.0, 0.0},
                               ROOT_TWO,
                               {3.0, 1.0, 4.0},
                               {7.0 / 3.0, 5.0 / 3.0, 4.0 / 3.0}}),
    [](const ::testing::TestParamInfo<CylinderProjectionCase> &testCase) {
      return std::string(testCase.param.name);
    });

constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();
constexpr double INFINITE = std::numeric_limits<double>::infinity();

struct RejectedSphereCase {
  const char *name;
  Vector3 centre;
  double radius;
};

class ProjectOntoSphereRejects : public ::testing::TestWithParam<RejectedSphereCase> {};

TEST_P(ProjectOntoSphereRejects, ASphereWithNoSurface) {
  const RejectedSphereCase &input = GetParam();

  EXPECT_THROW(static_cast<void>(projectOntoSphere(input.centre, input.radius)),
               std::invalid_argument);
}

INSTANTIATE_TEST_SUITE_P(
    Cases, ProjectOntoSphereRejects,
    ::testing::Values(RejectedSphereCase{"ZeroRadius", SPHERE_CENTRE, 0.0},
                      RejectedSphereCase{"NegativeRadius", SPHERE_CENTRE, -SPHERE_RADIUS},
                      RejectedSphereCase{"NaNRadius", SPHERE_CENTRE, NOT_A_NUMBER},
                      RejectedSphereCase{"InfiniteRadius", SPHERE_CENTRE, INFINITE},
                      RejectedSphereCase{"NaNCentre", {1.0, NOT_A_NUMBER, 3.0}, SPHERE_RADIUS},
                      RejectedSphereCase{"InfiniteCentre", {1.0, 2.0, -INFINITE}, SPHERE_RADIUS}),
    [](const ::testing::TestParamInfo<RejectedSphereCase> &testCase) {
      return std::string(testCase.param.name);
    });

// A cylinder of radius 3 m about the line through (1, 0, 0) m along z.
const Vector3 CYLINDER_AXIS_POINT{1.0, 0.0, 0.0};
const Vector3 CYLINDER_AXIS_DIRECTION{0.0, 0.0, 1.0};
constexpr double CYLINDER_RADIUS = 3.0;

TEST(ProjectOntoCylinder, RejectsAPointOnItsAxisWhichHasNoDirection) {
  const ets::test::SurfaceProjection projection =
      projectOntoCylinder(CYLINDER_AXIS_POINT, CYLINDER_AXIS_DIRECTION, CYLINDER_RADIUS);
  const Vector3 onAxis{1.0, 0.0, 7.0};

  EXPECT_THROW(static_cast<void>(projection(onAxis)), std::invalid_argument);
}

struct RejectedCylinderCase {
  const char *name;
  Vector3 axisPoint;
  Vector3 axisDirection;
  double radius;
};

class ProjectOntoCylinderRejects : public ::testing::TestWithParam<RejectedCylinderCase> {};

TEST_P(ProjectOntoCylinderRejects, ACylinderWithNoSurface) {
  const RejectedCylinderCase &input = GetParam();

  EXPECT_THROW(
      static_cast<void>(projectOntoCylinder(input.axisPoint, input.axisDirection, input.radius)),
      std::invalid_argument);
}

INSTANTIATE_TEST_SUITE_P(
    Cases, ProjectOntoCylinderRejects,
    ::testing::Values(
        RejectedCylinderCase{"ZeroRadius", CYLINDER_AXIS_POINT, CYLINDER_AXIS_DIRECTION, 0.0},
        RejectedCylinderCase{"NegativeRadius", CYLINDER_AXIS_POINT, CYLINDER_AXIS_DIRECTION,
                             -CYLINDER_RADIUS},
        RejectedCylinderCase{"NaNRadius", CYLINDER_AXIS_POINT, CYLINDER_AXIS_DIRECTION,
                             NOT_A_NUMBER},
        RejectedCylinderCase{"InfiniteRadius", CYLINDER_AXIS_POINT, CYLINDER_AXIS_DIRECTION,
                             INFINITE},
        RejectedCylinderCase{
            "ZeroAxisDirection", CYLINDER_AXIS_POINT, {0.0, 0.0, 0.0}, CYLINDER_RADIUS},
        RejectedCylinderCase{
            "NaNAxisDirection", CYLINDER_AXIS_POINT, {0.0, NOT_A_NUMBER, 1.0}, CYLINDER_RADIUS},
        RejectedCylinderCase{
            "InfiniteAxisDirection", CYLINDER_AXIS_POINT, {INFINITE, 0.0, 1.0}, CYLINDER_RADIUS},
        RejectedCylinderCase{
            "NaNAxisPoint", {NOT_A_NUMBER, 0.0, 0.0}, CYLINDER_AXIS_DIRECTION, CYLINDER_RADIUS},
        RejectedCylinderCase{
            "InfiniteAxisPoint", {1.0, 0.0, -INFINITE}, CYLINDER_AXIS_DIRECTION, CYLINDER_RADIUS}),
    [](const ::testing::TestParamInfo<RejectedCylinderCase> &testCase) {
      return std::string(testCase.param.name);
    });

} // namespace
