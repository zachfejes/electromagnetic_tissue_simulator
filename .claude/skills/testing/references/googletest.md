# GoogleTest Testing Reference

Read this when the project uses GoogleTest: `find_package(GTest`, `GTest::` targets, or `googletest` fetched in its CMake files. It applies in addition to the general guidance in `../SKILL.md`.

## Naming and Grouping

- GoogleTest has no nested `describe` blocks. Use the test suite name for the behavior category instead, combining the class and the category: `TetrahedralMeshConstruction`, `TetrahedralMeshRejectedInputs`, `MshReaderPhysicalGroups`.
- Write test names as actions in `PascalCase`: `TEST(TetrahedralMeshConstruction, StoresNodeCoordinates)`.
- Do not use underscores in suite or test names. GoogleTest builds class names from them, and underscores can produce collisions.
- Use `TEST_F` with a fixture class only when several tests share non-trivial setup. Build fresh state in the fixture's constructor or `SetUp()`; never share mutable state between tests through `static` members.

## Parameterized Tests

- Use `TEST_P` with a named case struct for symmetric and cardinality cases (zero/one/multiple, both directions, each invalid input). Give each case a `name` field and use it to name the instance:

  ```cpp
  struct InvalidConductivityCase {
    std::string name;
    double conductivity;
  };

  class MaterialRejectedConductivity : public ::testing::TestWithParam<InvalidConductivityCase> {};

  TEST_P(MaterialRejectedConductivity, ThrowsInvalidMaterialError) {
    MaterialSpec spec = VALID;
    spec.conductivity = GetParam().conductivity;
    EXPECT_THROW(Material{spec}, InvalidMaterialError);
  }

  INSTANTIATE_TEST_SUITE_P(
      Material, MaterialRejectedConductivity,
      ::testing::Values(InvalidConductivityCase{"Negative", -1.0},
                        InvalidConductivityCase{"NotANumber", std::numeric_limits<double>::quiet_NaN()},
                        InvalidConductivityCase{"Infinite", std::numeric_limits<double>::infinity()}),
      [](const auto& paramInfo) { return paramInfo.param.name; });
  ```

- Case names must be valid identifiers (letters and digits only).
- Don't name the name-generator lambda's parameter `info`: `INSTANTIATE_TEST_SUITE_P` already has a parameter called `info`, and GCC's `-Wshadow` turns that into an error.

## Assertions

- Use `EXPECT_*` by default so one test reports every failing check. Use `ASSERT_*` only when continuing would crash or be meaningless (for example, before indexing into a result whose size was just checked).
- Floating point: use `EXPECT_NEAR` with a named tolerance, or `EXPECT_DOUBLE_EQ` only when the value must be exact to within a few units in the last place. Never `EXPECT_EQ` on computed `double` values. See `numerical.md` for choosing tolerances.
- Prefer GoogleMock matchers for containers and structured results: `ElementsAre`, `UnorderedElementsAre`, `Pointwise(DoubleNear(tolerance), expected)`, `Field`, `Property`.

## Errors

- `EXPECT_THROW(statement, ExceptionType)` passes for the named type **or any type derived from it**. Name the most specific type the code throws, such as `InvalidMeshError`, not `std::runtime_error` or `std::exception`.
- Assert message text only when the message is a public contract, with `EXPECT_THAT([&] { ... }, ThrowsMessage<InvalidMeshError>(HasSubstr("physical group")))`.
- Use `EXPECT_NO_THROW` only when not throwing is the behavior under test, and then also assert the outcome.

## Mocks and Isolation

- Use GoogleMock only at external boundaries: file system, running external programs (such as Gmsh), clocks and randomness. Production code must take such a boundary as an interface or injected callable for this to work.
- Prefer `StrictMock` for boundaries where an unexpected call is a bug, and `NiceMock` otherwise. Do not leave `NaggyMock` warnings in test output.
- Never mock the class under test, and never mock value types such as meshes, materials or matrices; build real ones.
- Never commit a `DISABLED_` prefix or `GTEST_SKIP()`.
