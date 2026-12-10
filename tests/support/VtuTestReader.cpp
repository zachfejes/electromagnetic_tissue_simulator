#include "VtuTestReader.hpp"

#include <bit>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace ets::test {
namespace {

[[noreturn]] void fail(const std::string &problem) {
  throw std::runtime_error("VtuTestReader: " + problem);
}

std::string decodeEscapes(std::string_view text) {
  static const std::map<std::string_view, char> ENTITIES = {
      {"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}};
  std::string decoded;
  std::size_t position = 0;
  while (position < text.size()) {
    if (text[position] != '&') {
      decoded += text[position++];
      continue;
    }
    const std::size_t end = text.find(';', position);
    if (end == std::string_view::npos) {
      fail("unterminated escape in \"" + std::string(text) + "\"");
    }
    const auto entity = ENTITIES.find(text.substr(position, end - position + 1));
    if (entity == ENTITIES.end()) {
      fail("unknown escape in \"" + std::string(text) + "\"");
    }
    decoded += entity->second;
    position = end + 1;
  }
  return decoded;
}

struct Tag {
  std::string name;
  std::map<std::string, std::string> attributes;
  bool closing = false;
  bool selfClosing = false;
};

bool isSpace(char character) {
  return character == ' ' || character == '\n' || character == '\t' || character == '\r';
}

// Parses the inside of <...>, without the angle brackets.
Tag parseTag(std::string_view text) {
  Tag tag;
  if (!text.empty() && text.front() == '/') {
    tag.closing = true;
    text.remove_prefix(1);
  }
  if (!text.empty() && text.back() == '/') {
    tag.selfClosing = true;
    text.remove_suffix(1);
  }
  std::size_t position = 0;
  while (position < text.size() && !isSpace(text[position])) {
    tag.name += text[position++];
  }
  while (true) {
    while (position < text.size() && isSpace(text[position])) {
      ++position;
    }
    if (position == text.size()) {
      return tag;
    }
    const std::size_t equals = text.find('=', position);
    if (equals == std::string_view::npos || equals + 1 >= text.size() || text[equals + 1] != '"') {
      fail("malformed attribute in <" + std::string(text) + ">");
    }
    const std::size_t close = text.find('"', equals + 2);
    if (close == std::string_view::npos) {
      fail("unterminated attribute in <" + std::string(text) + ">");
    }
    const std::string name(text.substr(position, equals - position));
    if (!tag.attributes.emplace(name, decodeEscapes(text.substr(equals + 2, close - equals - 2)))
             .second) {
      fail("repeated attribute " + name);
    }
    position = close + 1;
  }
}

std::vector<std::string> nonBlankLines(std::string_view text) {
  std::vector<std::string> lines;
  std::istringstream stream{std::string(text)};
  std::string line;
  while (std::getline(stream, line)) {
    const std::size_t first = line.find_first_not_of(" \t\r");
    if (first == std::string::npos) {
      continue;
    }
    const std::size_t last = line.find_last_not_of(" \t\r");
    lines.push_back(line.substr(first, last - first + 1));
  }
  return lines;
}

std::vector<std::string> tokensOf(const VtuArray &array) {
  std::vector<std::string> tokens;
  for (const std::string &line : array.lines) {
    std::istringstream stream(line);
    std::string token;
    while (stream >> token) {
      tokens.push_back(token);
    }
  }
  return tokens;
}

template <typename Number> Number parseNumber(std::string_view token) {
  Number value{};
  const auto [stop, error] = std::from_chars(token.data(), token.data() + token.size(), value);
  if (error != std::errc{} || stop != token.data() + token.size()) {
    fail("not a number: \"" + std::string(token) + "\"");
  }
  return value;
}

// The bytes of an appended array, as `count` values of `Value`.
template <typename Value> std::vector<Value> decoded(const VtuArray &array) {
  if (array.bytes.size() % sizeof(Value) != 0) {
    fail("appended block of " + std::to_string(array.bytes.size()) +
         " bytes is not a whole number of values");
  }
  std::vector<Value> values(array.bytes.size() / sizeof(Value));
  std::memcpy(values.data(), array.bytes.data(), array.bytes.size());
  return values;
}

bool isAppended(const VtuArray &array) {
  const auto format = array.attributes.find("format");
  if (format == array.attributes.end()) {
    fail("array without a format");
  }
  if (format->second == "appended") {
    return true;
  }
  if (format->second != "ascii") {
    fail("unknown format \"" + format->second + "\"");
  }
  return false;
}

std::string typeOf(const VtuArray &array) {
  const auto type = array.attributes.find("type");
  if (type == array.attributes.end()) {
    fail("array without a type");
  }
  return type->second;
}

// Splits the raw appended data into the appended arrays' blocks. Each block is a
// UInt64 byte count followed by that many bytes; the blocks must be in array
// order, each array's offset must be where its block starts, and they must use
// up the data exactly.
void resolveAppended(VtuFile &file, std::string_view data) {
  std::uint64_t next = 0;
  for (std::vector<VtuArray> *section :
       {&file.fieldData, &file.pointData, &file.cellData, &file.points, &file.cells}) {
    for (VtuArray &array : *section) {
      if (!isAppended(array)) {
        continue;
      }
      const auto offset = array.attributes.find("offset");
      if (offset == array.attributes.end() || offset->second != std::to_string(next)) {
        fail("appended array's offset is not " + std::to_string(next));
      }
      std::uint64_t count = 0;
      if (data.size() - next < sizeof(count)) {
        fail("appended data ends inside a byte count");
      }
      std::memcpy(&count, data.data() + next, sizeof(count));
      next += sizeof(count);
      if (data.size() - next < count) {
        fail("appended data ends inside a block");
      }
      array.bytes = std::string(data.substr(next, count));
      next += count;
    }
  }
  if (next != data.size()) {
    fail(std::to_string(data.size() - next) + " unused bytes of appended data");
  }
}

std::vector<VtuArray> *sectionFor(VtuFile &file, const std::string &name) {
  if (name == "FieldData") {
    return &file.fieldData;
  }
  if (name == "PointData") {
    return &file.pointData;
  }
  if (name == "CellData") {
    return &file.cellData;
  }
  if (name == "Points") {
    return &file.points;
  }
  if (name == "Cells") {
    return &file.cells;
  }
  return nullptr;
}

} // namespace

std::string fileContents(const std::filesystem::path &path) {
  std::ifstream stream(path, std::ios::binary);
  if (!stream) {
    fail("cannot open " + path.string());
  }
  return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

VtuFile readVtuFile(const std::filesystem::path &path) {
  constexpr std::string_view APPENDED_START = "<AppendedData encoding=\"raw\">";
  constexpr std::string_view APPENDED_END = "\n  </AppendedData>\n</VTKFile>\n";
  const std::string contents = fileContents(path);
  // The raw appended data can hold any bytes, so only the text before it is parsed as XML.
  const std::size_t appendedStart = contents.find(APPENDED_START);
  const std::string text = contents.substr(0, appendedStart);
  VtuFile file;
  std::vector<VtuArray> *section = nullptr;
  std::size_t position = 0;
  while ((position = text.find('<', position)) != std::string::npos) {
    const std::size_t end = text.find('>', position);
    if (end == std::string::npos) {
      fail("unterminated tag");
    }
    const std::string_view inside = std::string_view(text).substr(position + 1, end - position - 1);
    position = end + 1;
    if (inside.starts_with('?')) {
      continue; // the XML declaration
    }
    const Tag tag = parseTag(inside);
    if (tag.closing) {
      if (sectionFor(file, tag.name) != nullptr) {
        section = nullptr;
      }
      continue;
    }
    if (tag.name == "VTKFile") {
      file.fileAttributes = tag.attributes;
    } else if (tag.name == "Piece") {
      file.pieceAttributes = tag.attributes;
    } else if (std::vector<VtuArray> *found = sectionFor(file, tag.name)) {
      section = found;
    } else if (tag.name == "DataArray" || tag.name == "Array") {
      if (section == nullptr) {
        fail("<" + tag.name + "> outside a section");
      }
      if (tag.selfClosing) {
        section->push_back({tag.name, tag.attributes, {}, {}});
        continue;
      }
      const std::string closing = "</" + tag.name + ">";
      const std::size_t contentEnd = text.find(closing, position);
      if (contentEnd == std::string::npos) {
        fail("unterminated <" + tag.name + ">");
      }
      section->push_back(
          {tag.name,
           tag.attributes,
           nonBlankLines(std::string_view(text).substr(position, contentEnd - position)),
           {}});
      position = contentEnd + closing.size();
    } else if (tag.name != "UnstructuredGrid") {
      fail("unexpected element <" + tag.name + ">");
    }
  }
  std::string_view data;
  if (appendedStart != std::string::npos) {
    // VTK's layout: the start tag, a line break, indentation, then "_" and the data.
    const std::size_t underscore = contents.find('_', appendedStart);
    if (underscore == std::string::npos ||
        contents.find_first_not_of(" \n", appendedStart + APPENDED_START.size()) != underscore) {
      fail("appended data does not start with \"_\"");
    }
    data = std::string_view(contents).substr(underscore + 1);
    if (!data.ends_with(APPENDED_END)) {
      fail("appended data is not followed by </AppendedData> and </VTKFile>");
    }
    data.remove_suffix(APPENDED_END.size());
  }
  resolveAppended(file, data);
  return file;
}

const VtuArray &arrayNamed(const std::vector<VtuArray> &arrays, std::string_view name) {
  const VtuArray *found = nullptr;
  for (const VtuArray &array : arrays) {
    const auto attribute = array.attributes.find("Name");
    if (attribute != array.attributes.end() && attribute->second == name) {
      if (found != nullptr) {
        fail("two arrays named \"" + std::string(name) + "\"");
      }
      found = &array;
    }
  }
  if (found == nullptr) {
    fail("no array named \"" + std::string(name) + "\"");
  }
  return *found;
}

std::vector<std::string> namesOf(const std::vector<VtuArray> &arrays) {
  std::vector<std::string> names;
  for (const VtuArray &array : arrays) {
    const auto attribute = array.attributes.find("Name");
    names.push_back(attribute == array.attributes.end() ? std::string() : attribute->second);
  }
  return names;
}

std::vector<double> doublesOf(const VtuArray &array) {
  if (isAppended(array)) {
    if (typeOf(array) != "Float64") {
      fail("doublesOf an array of type " + typeOf(array));
    }
    return decoded<double>(array);
  }
  std::vector<double> values;
  for (const std::string &token : tokensOf(array)) {
    values.push_back(parseNumber<double>(token));
  }
  return values;
}

std::vector<std::int64_t> integersOf(const VtuArray &array) {
  if (isAppended(array)) {
    const std::string type = typeOf(array);
    const auto widened = [](const auto &narrow) {
      return std::vector<std::int64_t>(narrow.begin(), narrow.end());
    };
    if (type == "Int64") {
      return decoded<std::int64_t>(array);
    }
    if (type == "UInt32") {
      return widened(decoded<std::uint32_t>(array));
    }
    if (type == "UInt8") {
      return widened(decoded<std::uint8_t>(array));
    }
    fail("integersOf an array of type " + type);
  }
  std::vector<std::int64_t> values;
  for (const std::string &token : tokensOf(array)) {
    values.push_back(parseNumber<std::int64_t>(token));
  }
  return values;
}

std::vector<std::string> stringsOf(const VtuArray &array) {
  constexpr std::int64_t LARGEST_BYTE = 255;
  std::vector<std::string> strings;
  std::string current;
  bool open = false;
  std::vector<std::int64_t> codes;
  if (isAppended(array)) {
    if (typeOf(array) != "String") {
      fail("stringsOf an array of type " + typeOf(array));
    }
    for (const char byte : array.bytes) {
      codes.push_back(static_cast<unsigned char>(byte));
    }
  } else {
    codes = integersOf(array);
  }
  for (const std::int64_t code : codes) {
    if (code < 0 || code > LARGEST_BYTE) {
      fail("string byte out of range: " + std::to_string(code));
    }
    if (code == 0) {
      strings.push_back(current);
      current.clear();
      open = false;
    } else {
      current += static_cast<char>(static_cast<unsigned char>(code));
      open = true;
    }
  }
  if (open) {
    fail("string without its terminating 0");
  }
  return strings;
}

std::vector<std::uint64_t> bitsOf(const std::vector<double> &values) {
  std::vector<std::uint64_t> bits;
  bits.reserve(values.size());
  for (const double value : values) {
    bits.push_back(std::bit_cast<std::uint64_t>(value));
  }
  return bits;
}

} // namespace ets::test
