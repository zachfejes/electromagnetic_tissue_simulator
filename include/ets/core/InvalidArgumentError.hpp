#pragma once

/// @file
/// @brief The error thrown for an invalid argument to a library function.

#include "ets/core/Error.hpp"

namespace ets {

/// @brief Thrown when an argument to a library function is invalid (D-83).
///
/// The message names the offending field or argument and says what is wrong.
class InvalidArgumentError : public Error {
public:
  using Error::Error;
};

} // namespace ets
