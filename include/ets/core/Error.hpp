#pragma once

/// @file
/// @brief Base class of every exception the ets library throws.

#include <stdexcept>

namespace ets {

/// @brief Base class of every exception the ets library throws (D-58).
///
/// Catch `ets::Error` to handle any library error; catch a derived class for a
/// specific kind.
class Error : public std::runtime_error {
public:
  using std::runtime_error::runtime_error;
};

} // namespace ets
