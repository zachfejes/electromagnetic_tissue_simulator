#include "ets/core/Version.hpp"

#include <gtest/gtest.h>

#include <string_view>

namespace {

TEST(LibraryVersion, ReturnsProjectVersion) {
  // Must match the VERSION in the top-level CMakeLists.txt. Update both together
  // when releasing, so a version bump is always deliberate.
  constexpr std::string_view EXPECTED_VERSION = "0.0.0";

  EXPECT_EQ(ets::libraryVersion(), EXPECTED_VERSION);
}

} // namespace
