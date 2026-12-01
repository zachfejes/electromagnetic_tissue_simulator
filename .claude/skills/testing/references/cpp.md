# C++ Testing Reference

Read this when the project contains C++ sources (`*.cpp`, `*.hpp`) or a `CMakeLists.txt` that enables `CXX`. It applies in addition to the general guidance in `../SKILL.md`.

## File Organization

- Mirror the source tree under the test directory, one test file per source file, named after the class it tests with a `Test` suffix:

  ```text
  src/core/TetrahedralMesh.cpp     → tests/unit/core/TetrahedralMeshTest.cpp
  include/ets/core/MshReader.hpp   → tests/unit/core/MshReaderTest.cpp
  ```

- A header-only class with logic gets a test file. A header with only declarations, plain data structs or constants does not.
- Test files include only the public header of the code under test, the way a user of the library would. Do not include private implementation headers or `.cpp` files.

## Fixtures and Literals

- Define shared test constants as `constexpr` (or `const` for types that can't be `constexpr`) in a test-only header, for example `tests/support/TestConstants.hpp`, inside a test namespace.
- Define `VALID` as a `const` (preferably `constexpr`) object local to the test file or fixture. Copy it and override only the fields under test:

  ```cpp
  constexpr MaterialSpec VALID{.conductivity = 5.8e7, .relativePermeability = 1.0};

  TEST(MaterialConstruction, StoresConductivity) {
    constexpr double INPUT_CONDUCTIVITY = 3.5e7;
    constexpr double EXPECTED_CONDUCTIVITY = 3.5e7;
    MaterialSpec spec = VALID;
    spec.conductivity = INPUT_CONDUCTIVITY;

    const Material material(spec);

    EXPECT_DOUBLE_EQ(material.conductivity(), EXPECTED_CONDUCTIVITY);
  }
  ```

- Pass inputs by value or `const&` so the code under test can't change them. If the API takes a non-const reference, assert against a separately written expected value, never against the object passed in.
- Include the unit in the name of every physical test literal (`TEST_WIRE_RADIUS_M`, `TEST_FREQUENCY_HZ`).

## Construct Subjects Through the Public Interface

```cpp
// preferred: the public constructor or factory validates and builds the object
const auto mesh = TetrahedralMesh::fromNodesAndElements(TEST_NODES, TEST_ELEMENTS);

// avoid: friend declarations, #define private public, or reaching into internals
```

- Do not add `friend` test classes or test-only accessors to production code. Test through the public API; if that is not enough, the design needs to change.

## Types in Tests

- Check compile-time contracts with `static_assert` in the test file (for example `static_assert(std::is_nothrow_move_constructible_v<TetrahedralMesh>)`), not with runtime tests.
- Do not write runtime tests that only restate what the compiler enforces, such as a member's type.
- Avoid casts in tests. A narrow cast is acceptable only when a test deliberately passes an out-of-range value to check runtime validation.

## Errors

- The library throws exceptions for invalid input at the public API. Test each `throw` with the most specific exception type (see `googletest.md`).
- Debug-build assertions (`assert`) in internal code are not part of the public contract. Do not write death tests for them.

## Memory and Resource Safety

- Tests must pass cleanly under AddressSanitizer and UndefinedBehaviorSanitizer when the project provides a sanitizer build. A sanitizer report is a test failure, not a warning.
- Prefer value types and RAII in tests. No raw `new`/`delete`.
