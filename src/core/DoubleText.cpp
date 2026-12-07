#include "DoubleText.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <string>

namespace ets::detail {

std::string shortestText(double value) {
  // The longest shortest form is 24 characters, such as -2.2250738585072014e-308.
  constexpr std::size_t MAX_TEXT = 32;
  std::array<char, MAX_TEXT> text{};
  const std::to_chars_result result = std::to_chars(text.data(), text.data() + text.size(), value);
  return {text.data(), result.ptr};
}

} // namespace ets::detail
