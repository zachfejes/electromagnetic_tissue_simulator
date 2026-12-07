#include "NameText.hpp"

#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>

namespace ets::detail {

namespace {

// The range of bytes allowed at a position within a UTF-8 sequence.
struct ByteRange {
  unsigned low;
  unsigned high;
};

// The range allowed for the continuation byte at `index` (1 to 3) of a sequence
// with this lead byte. The second byte of some sequences has a narrower range,
// which rules out overlong forms, surrogates (U+D800 to U+DFFF) and code points
// above U+10FFFF (table 3-7 of the Unicode standard).
ByteRange continuationRange(unsigned char lead, std::size_t index) {
  if (index == 1) {
    if (lead == 0xE0) {
      return {.low = 0xA0, .high = 0xBF};
    }
    if (lead == 0xED) {
      return {.low = 0x80, .high = 0x9F};
    }
    if (lead == 0xF0) {
      return {.low = 0x90, .high = 0xBF};
    }
    if (lead == 0xF4) {
      return {.low = 0x80, .high = 0x8F};
    }
  }
  return {.low = 0x80, .high = 0xBF};
}

// Whether the name has a byte in the range at the offset.
bool hasByteInRange(std::string_view name, std::size_t offset, ByteRange range) {
  if (offset >= name.size()) {
    return false;
  }
  const auto byte = static_cast<unsigned char>(name[offset]);
  return byte >= range.low && byte <= range.high;
}

// The length of the UTF-8 sequence that starts with the lead byte, or 0 if no
// sequence starts with it.
std::size_t sequenceLength(unsigned char lead) {
  if (lead < 0x80) {
    return 1;
  }
  if (lead >= 0xC2 && lead <= 0xDF) {
    return 2;
  }
  if (lead >= 0xE0 && lead <= 0xEF) {
    return 3;
  }
  if (lead >= 0xF0 && lead <= 0xF4) {
    return 4;
  }
  return 0;
}

// The length of the valid UTF-8 sequence at the offset, or 0 if the bytes
// there aren't valid UTF-8.
std::size_t validSequenceLength(std::string_view name, std::size_t offset) {
  const auto lead = static_cast<unsigned char>(name[offset]);
  const std::size_t length = sequenceLength(lead);
  for (std::size_t index = 1; index < length; ++index) {
    if (!hasByteInRange(name, offset + index, continuationRange(lead, index))) {
      return 0;
    }
  }
  return length;
}

// The byte offset of the first sequence in the name that isn't valid UTF-8.
std::optional<std::size_t> findInvalidUtf8(std::string_view name) {
  for (std::size_t offset = 0; offset < name.size();) {
    const std::size_t length = validSequenceLength(name, offset);
    if (length == 0) {
      return offset;
    }
    offset += length;
  }
  return std::nullopt;
}

// The code point of the valid UTF-8 sequence at the offset if it is a control
// character (U+0000 to U+001F, U+007F to U+009F). UTF-8 encodes U+0080 to
// U+009F as 0xC2 followed by 0x80 to 0x9F, so no code point needs decoding in
// full.
std::optional<unsigned> controlCodePointAt(std::string_view name, std::size_t offset) {
  const auto lead = static_cast<unsigned char>(name[offset]);
  if (lead < 0x20 || lead == 0x7F) {
    return lead;
  }
  if (lead == 0xC2) {
    const auto second = static_cast<unsigned char>(name[offset + 1]);
    if (second <= 0x9F) {
      return second;
    }
  }
  return std::nullopt;
}

// A control character in a name: its byte offset and code point.
struct ControlCharacter {
  std::size_t offset;
  unsigned codePoint;
};

// The first control character in a name that is valid UTF-8.
std::optional<ControlCharacter> findControlCharacter(std::string_view name) {
  for (std::size_t offset = 0; offset < name.size();) {
    if (const std::optional<unsigned> codePoint = controlCodePointAt(name, offset)) {
      return ControlCharacter{.offset = offset, .codePoint = *codePoint};
    }
    offset += validSequenceLength(name, offset);
  }
  return std::nullopt;
}

} // namespace

std::optional<NameTextProblem> findNameTextProblem(std::string_view text) {
  if (const std::optional<std::size_t> offset = findInvalidUtf8(text)) {
    return NameTextProblem{.kind = NameTextProblem::Kind::InvalidUtf8,
                           .description = std::format("is not valid UTF-8 at byte {}", *offset)};
  }
  if (const std::optional<ControlCharacter> control = findControlCharacter(text)) {
    return NameTextProblem{.kind = NameTextProblem::Kind::ControlCharacter,
                           .description =
                               std::format("contains control character U+{:04X} at byte {}",
                                           control->codePoint, control->offset)};
  }
  return std::nullopt;
}

// The name with each control character and each byte that isn't part of a
// valid UTF-8 sequence written as \xNN, for quoting in a message.
std::string escapedName(std::string_view name) {
  std::string escaped;
  for (std::size_t offset = 0; offset < name.size();) {
    const std::size_t validLength = validSequenceLength(name, offset);
    const std::size_t length = (validLength == 0) ? 1 : validLength;
    const std::string_view bytes = name.substr(offset, length);
    if (validLength != 0 && !controlCodePointAt(name, offset).has_value()) {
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
