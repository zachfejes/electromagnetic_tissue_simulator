#pragma once

/// @file
/// @brief The error thrown when a file can't be opened, read or written.

#include "ets/core/Error.hpp"

namespace ets {

/// @brief Thrown when a file can't be opened, read or written (D-88).
///
/// The message names the path and the system's reason.
class FileError : public Error {
public:
  using Error::Error;
};

} // namespace ets
