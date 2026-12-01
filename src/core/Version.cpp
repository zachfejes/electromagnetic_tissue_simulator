#include "ets/core/Version.hpp"

#include "VersionString.hpp"

#include <string_view>

namespace ets {

std::string_view libraryVersion() noexcept { return detail::LIBRARY_VERSION; }

} // namespace ets
