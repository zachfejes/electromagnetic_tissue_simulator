#pragma once

/// @file
/// @brief Querying the version of the ets library.

#include <string_view>

namespace ets {

/// @brief Returns the version of the ets library this program is linked against.
///
/// The version follows Semantic Versioning (D-29) and is formatted as
/// `major.minor.patch`, for example `0.1.0`.
///
/// @return The library version string. The view refers to static storage and stays
///         valid for the lifetime of the program.
[[nodiscard]] std::string_view libraryVersion() noexcept;

} // namespace ets
