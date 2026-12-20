#pragma once

/// @file
/// @brief The error thrown when a linear solve fails or is not accurate enough.

#include "ets/core/Error.hpp"

namespace ets {

/// @brief Thrown when a solver can't produce an accurate answer from valid input (D-144).
///
/// The message says which check failed and gives the values it compared, such as the backward
/// error of the solve, its limit and the number of unknowns.
class SolverError : public Error {
public:
  using Error::Error;
};

} // namespace ets
