#include "NameText.hpp"

#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>

namespace ets::detail {

namespace {

// A decoded UTF-8 character: its code point and how many bytes it takes.
struct Decoded {
  char32_t codePoint;
  std::size_t length;
};

constexpr unsigned CONTINUATION_LOW = 0x80;
constexpr unsigned CONTINUATION_HIGH = 0xBF;

// Decodes the character starting at `offset`, or returns nothing if the bytes
// there aren't valid UTF-8. Follows the well-formed byte sequences of RFC 3629,
// table 3-7 of the Unicode standard: no overlong forms, no surrogates
// (U+D800 to U+DFFF) and nothing above U+10FFFF.
std::optional<Decoded> decodeAt(std::string_view text, std::size_t offset) {
  const auto byteAt = [text](std::size_t index) {
    return static_cast<unsigned>(static_cast<unsigned char>(text[index]));
  };
  const unsigned lead = byteAt(offset);
  if (lead < CONTINUATION_LOW) {
    return Decoded{.codePoint = lead, .length = 1};
  }
  std::size_t length = 0;
  char32_t codePoint = 0;
  // The allowed range of the second byte; later bytes are always 0x80 to 0xBF.
  unsigned secondLow = CONTINUATION_LOW;
  unsigned secondHigh = CONTINUATION_HIGH;
  if (lead >= 0xC2 && lead <= 0xDF) {
    length = 2;
    codePoint = lead & 0x1FU;
  } else if (lead >= 0xE0 && lead <= 0xEF) {
    length = 3;
    codePoint = lead & 0x0FU;
    secondLow = (lead == 0xE0) ? 0xA0 : secondLow;   // no overlong forms
    secondHigh = (lead == 0xED) ? 0x9F : secondHigh; // no surrogates
  } else if (lead >= 0xF0 && lead <= 0xF4) {
    length = 4;
    codePoint = lead & 0x07U;
    secondLow = (lead == 0xF0) ? 0x90 : secondLow;   // no overlong forms
    secondHigh = (lead == 0xF4) ? 0x8F : secondHigh; // nothing above U+10FFFF
  } else {
    return std::nullopt;
  }
  if (text.size() - offset < length) {
    return std::nullopt;
  }
  for (std::size_t index = 1; index < length; ++index) {
    const unsigned byte = byteAt(offset + index);
    const unsigned low = (index == 1) ? secondLow : CONTINUATION_LOW;
    const unsigned high = (index == 1) ? secondHigh : CONTINUATION_HIGH;
    if (byte < low || byte > high) {
      return std::nullopt;
    }
    codePoint = (codePoint << 6U) | (byte & 0x3FU);
  }
  return Decoded{.codePoint = codePoint, .length = length};
}

bool isControlCharacter(char32_t codePoint) {
  return codePoint < 0x20 || (codePoint >= 0x7F && codePoint <= 0x9F);
}

} // namespace

std::optional<NameTextProblem> findNameTextProblem(std::string_view text) {
  // Invalid UTF-8 anywhere is reported ahead of a control character (D-100),
  // so the first control character is kept until the whole text is decoded.
  std::optional<NameTextProblem> controlCharacter;
  for (std::size_t offset = 0; offset < text.size();) {
    const std::optional<Decoded> decoded = decodeAt(text, offset);
    if (!decoded.has_value()) {
      return NameTextProblem{.kind = NameTextProblem::Kind::InvalidUtf8,
                             .description = std::format("is not valid UTF-8 at byte {}", offset)};
    }
    if (!controlCharacter.has_value() && isControlCharacter(decoded->codePoint)) {
      controlCharacter = NameTextProblem{
          .kind = NameTextProblem::Kind::ControlCharacter,
          .description = std::format("contains control character U+{:04X} at byte {}",
                                     static_cast<unsigned>(decoded->codePoint), offset)};
    }
    offset += decoded->length;
  }
  return controlCharacter;
}

std::string escapedName(std::string_view text) {
  std::string escaped;
  for (std::size_t offset = 0; offset < text.size();) {
    const std::optional<Decoded> decoded = decodeAt(text, offset);
    const std::size_t length = decoded.has_value() ? decoded->length : 1;
    const std::string_view bytes = text.substr(offset, length);
    if (decoded.has_value() && !isControlCharacter(decoded->codePoint)) {
      escaped += bytes;
    } else {
      for (const char byte : bytes) {
        escaped += std::format("\\x{:02X}", static_cast<unsigned char>(byte));
      }
    }
    offset += length;
  }
  return escaped;
}

} // namespace ets::detail
