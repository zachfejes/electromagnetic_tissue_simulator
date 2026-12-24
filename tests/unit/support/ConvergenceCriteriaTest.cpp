// The refinement studies' convergence criteria (D-164), checked on errors whose orders can be
// written out.

#include "ConvergenceCriteria.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

namespace {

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

} // namespace
