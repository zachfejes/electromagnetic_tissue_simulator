#include "ets/core/MeshValidationError.hpp"

#include "ets/core/Error.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace {

static_assert(std::is_base_of_v<ets::Error, ets::MeshValidationError>);
static_assert(std::is_base_of_v<std::runtime_error, ets::Error>);

using Reason = ets::MeshValidationError::Reason;
using Item = ets::MeshValidationError::Item;

TEST(MeshValidationErrorConstruction, ReportsReasonItemIndexAndMessage) {
  constexpr std::size_t INPUT_INDEX = 7;
  const std::string inputMessage = "tetrahedron 7 is inverted";
  constexpr Reason EXPECTED_REASON = Reason::InvertedTetrahedron;
  constexpr Item EXPECTED_ITEM = Item::Tetrahedron;
  constexpr std::size_t EXPECTED_INDEX = 7;
  const std::string expectedMessage = "tetrahedron 7 is inverted";

  const ets::MeshValidationError error(Reason::InvertedTetrahedron, Item::Tetrahedron, INPUT_INDEX,
                                       inputMessage);

  EXPECT_EQ(error.reason(), EXPECTED_REASON);
  EXPECT_EQ(error.item(), EXPECTED_ITEM);
  EXPECT_EQ(error.index(), EXPECTED_INDEX);
  EXPECT_EQ(error.what(), expectedMessage);
}

} // namespace
