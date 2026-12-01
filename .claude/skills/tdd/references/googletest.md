# GoogleTest TDD Reference

Read this when the project uses GoogleTest: `find_package(GTest`, `GTest::` targets, or `googletest` fetched in its CMake files. It covers how to run the cycle with GoogleTest; test-writing guidance is in the `/testing` skill.

## Running the Nearest Relevant Test Target

- Prefer the focused-test command in the project's `CLAUDE.md`, if one is documented.
- Otherwise, rebuild only the test executable that contains the test, then run it directly with a filter:

  ```sh
  cmake --build build --target <test-target>
  ./build/<path>/<test-target> --gtest_filter='TetrahedralMeshConstruction.*'
  ```

- Or run through CTest by name: `ctest --test-dir build -R '<regex>' --output-on-failure`. This needs tests registered with `gtest_discover_tests`, so each GoogleTest case is its own CTest test.
- Always rebuild before running. A stale binary runs the old code and gives a false Red or a false Green.
- Focus tests with `--gtest_filter`, never by editing the test. Never commit a `DISABLED_` prefix or `GTEST_SKIP()`.
- Use `--gtest_repeat=N --gtest_shuffle` when checking that results don't depend on test order or shared state.

## Red

- A valid Red failure is an `EXPECT_*` or `ASSERT_*` failure, or a matcher mismatch, with the expected and actual values printed.
- A compile error, a linker error, or a crash (segmentation fault, abort, sanitizer report) is not a valid Red result. Fix the build or the stub (see `cpp.md`) and run again.
- When no neutral return value exists, a stub that throws `std::logic_error("Not implemented: ...")` is acceptable. GoogleTest reports `C++ exception with description "Not implemented: ..."` as that test's failure. For a test that expects a specific exception, `EXPECT_THROW` reports that a different type was thrown, which is also a valid assertion failure.

## Refactor Red Check

- Temporarily replace the production implementation for the behavior with a stub (see `cpp.md`), rebuild, confirm the test fails on its assertion, then restore the implementation, rebuild, and confirm it passes.
