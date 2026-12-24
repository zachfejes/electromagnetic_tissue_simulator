// The refinement studies' convergence criteria (D-164), checked on errors whose orders can be
// written out.

#include "ConvergenceCriteria.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

namespace {

using ets::test::largestDrop;
using ets::test::observedOrders;

// Each order is ln(ratio) / ln(2) of exact binary ratios, so only the logarithms' rounding
// separates it from the written value: a few units in the last place.
constexpr double ROUNDING_TOLERANCE = 1e-14;

TEST(ObservedOrders, AreTheOrdersBetweenEachPairOfSuccessiveMeshes) {
  // Each size halves; the errors fall by 4, 5 and 8, so the orders are 2, log₂ 5 and 3.
  const std::vector<double> errors{0.16, 0.04, 0.008, 0.001};
  const std::vector<double> sizes{0.4, 0.2, 0.1, 0.05};
  const std::vector<double> expectedOrders{2.0, 2.321928094887362, 3.0};

  EXPECT_THAT(observedOrders(errors, sizes),
              ::testing::Pointwise(::testing::DoubleNear(ROUNDING_TOLERANCE), expectedOrders));
}

TEST(ObservedOrders, OfTwoMeshesAreTheirOneOrder) {
  // The smallest study: one pair, whose error falls by 4 as the size halves.
  const std::vector<double> errors{0.16, 0.04};
  const std::vector<double> sizes{0.4, 0.2};
  const std::vector<double> expectedOrders{2.0};

  EXPECT_THAT(observedOrders(errors, sizes),
              ::testing::Pointwise(::testing::DoubleNear(ROUNDING_TOLERANCE), expectedOrders));
}

struct RejectedStudyCase {
  const char *name;
  std::vector<double> errors;
  std::vector<double> sizes;
};

class ObservedOrdersReject : public ::testing::TestWithParam<RejectedStudyCase> {};

TEST_P(ObservedOrdersReject, AStudyWithNoPairOfMeshes) {
  const RejectedStudyCase &input = GetParam();

  EXPECT_THROW(static_cast<void>(observedOrders(input.errors, input.sizes)), std::invalid_argument);
}

INSTANTIATE_TEST_SUITE_P(
    Cases, ObservedOrdersReject,
    ::testing::Values(RejectedStudyCase{"NoMeshes", {}, {}},
                      RejectedStudyCase{"OneMesh", {0.16}, {0.4}},
                      RejectedStudyCase{"MoreSizesThanErrors", {0.16, 0.04}, {0.4, 0.2, 0.1}},
                      RejectedStudyCase{"MoreErrorsThanSizes", {0.16, 0.04, 0.008}, {0.4, 0.2}}),
    [](const ::testing::TestParamInfo<RejectedStudyCase> &testCase) {
      return std::string(testCase.param.name);
    });

struct DropCase {
  const char *name;
  std::vector<double> orders;
  double expectedDrop;
};

class LargestDrop : public ::testing::TestWithParam<DropCase> {};

TEST_P(LargestDrop, IsTheLargestFallFromOneOrderToTheNext) {
  const DropCase &input = GetParam();

  EXPECT_NEAR(largestDrop(input.orders), input.expectedDrop, ROUNDING_TOLERANCE);
}

INSTANTIATE_TEST_SUITE_P(
    Cases, LargestDrop,
    ::testing::Values(
        // Careful nesting's potential orders on the two-layer octant: they only rise.
        DropCase{"Rising", {1.867, 1.930, 1.972}, 0.0},
        // A planted interface defect's potential orders: falls of 0.06 and then 0.17.
        DropCase{"Falling", {1.79, 1.73, 1.56}, 0.17},
        // One fall of 0.05 between rises.
        DropCase{"OneDip", {1.90, 1.95, 1.90, 1.97}, 0.05},
        // The largest fall, 0.05, from the first order to the second; then a fall of 0.02.
        DropCase{"FirstFallLargest", {1.95, 1.90, 1.88}, 0.05}),
    [](const ::testing::TestParamInfo<DropCase> &testCase) {
      return std::string(testCase.param.name);
    });

} // namespace
