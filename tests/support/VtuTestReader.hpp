#pragma once

// A test-only reader for the `.vtu` files `ets::writeVtu` writes (D-111). It
// understands just enough XML for that output: elements, attributes and the
// text inside each data array. It throws std::runtime_error on anything it
// doesn't expect, so a malformed file fails the test that reads it.

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace ets::test {

// One <DataArray> or <Array> element.
struct VtuArray {
  std::string element;                           // "DataArray" or "Array"
  std::map<std::string, std::string> attributes; // with XML escapes decoded
  std::vector<std::string> lines;                // the content's non-blank lines, trimmed
};

// The parts of a `.vtu` file, each list in file order.
struct VtuFile {
  std::map<std::string, std::string> fileAttributes;  // of <VTKFile>
  std::map<std::string, std::string> pieceAttributes; // of <Piece>
  std::vector<VtuArray> fieldData;
  std::vector<VtuArray> pointData;
  std::vector<VtuArray> cellData;
  std::vector<VtuArray> points;
  std::vector<VtuArray> cells;
};

VtuFile readVtuFile(const std::filesystem::path &path);

// The array with the given Name attribute; throws if there isn't exactly one.
const VtuArray &arrayNamed(const std::vector<VtuArray> &arrays, std::string_view name);
// Not from a temporary file: the reference would dangle at the end of the statement.
const VtuArray &arrayNamed(std::vector<VtuArray> &&arrays, std::string_view name) = delete;

// The names of the arrays, in order.
std::vector<std::string> namesOf(const std::vector<VtuArray> &arrays);

// Every whitespace-separated value of an array, parsed exactly.
std::vector<double> doublesOf(const VtuArray &array);
std::vector<std::int64_t> integersOf(const VtuArray &array);

// The strings of a VTK ASCII String array: byte values, each string ending in 0.
std::vector<std::string> stringsOf(const VtuArray &array);

// The bit patterns of doubles, so tests can compare values exactly, sign of zero included.
std::vector<std::uint64_t> bitsOf(const std::vector<double> &values);

// The whole file as bytes.
std::string fileContents(const std::filesystem::path &path);

} // namespace ets::test
