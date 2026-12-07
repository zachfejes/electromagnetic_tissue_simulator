#pragma once

// Internal: writing doubles as text that reads back exactly.

#include <string>

namespace ets::detail {

/// The shortest text that reads back to exactly the same double, independent of the
/// locale (D-106); for example `0.1`, `-0`, `5.8e+07`, `nan` or `-inf`.
std::string shortestText(double value);

} // namespace ets::detail
