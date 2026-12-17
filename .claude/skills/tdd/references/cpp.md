# C++ TDD Reference

Read this when the project contains C++ sources (`*.cpp`, `*.hpp`) or a `CMakeLists.txt` that enables `CXX`. It covers how to run the cycle in C++; test-writing guidance is in the `/testing` skill.

## Red: Compiling and Linking Before Production Code Exists

A test that does not compile or link is not a valid Red result. Add the minimum needed for the test to build, so that it fails on its assertion:

- Declare the planned API in its real header with its real intended signature, `const`-ness, `noexcept` and types.
- Define it in the matching `.cpp` file with a stub that returns a type-correct neutral value (an empty container, `0.0`, a default-constructed value, an unchanged input), so the failure is an assertion failure.
- When no neutral value exists, throw `std::logic_error("Not implemented: <name>")`. A test expecting a value then fails with an unexpected exception, which GoogleTest reports as a failure of that test, not a crash.
- An `undefined reference` linker error is not a valid Red result. Every declared function needs a stub definition, and new source files must be added to the CMake target.
- Keep track of every stub, temporary declaration and placeholder. Replace or remove each one before declaring the slice complete (see Verification, step 7).

## Refactor Red Check

- To temporarily revert a behavior, replace the function body with the same kind of neutral stub used in Red, keeping the signature, rebuild, confirm the test fails on its assertion, then restore the implementation.
- The Verification slice revert check works the same way: keep every public declaration and signature the slice added and replace each body with a neutral stub, so the tests still compile and link.
- Run revert checks and mutants in a build with standard library assertions on (see the `/testing` C++ reference), and under a time limit (`timeout 300 <test binary>`). A stub or mutant that reads out of range is undefined behaviour: in an unchecked build it may pass, crash at random or hang.
- If a mutant is killed only by a crash or a hang, rerun it in the sanitizer build. Record the report it gives (assertion message, AddressSanitizer or UndefinedBehaviorSanitizer error and location). If neither build reports anything deterministic, treat the mutant as surviving and add a test.

## Verification

- A successful test run is not a successful build. Build every target with the project's full warning set (warnings as errors) on every configured compiler, since the test build may use different flags.
- Run the project's static analysis (e.g. clang-tidy) and formatting check (e.g. clang-format) on the changed files.
- Check that no header the slice added is missing from the installed public headers, and that public headers include what they use.
- Run the full test suite in the project's sanitizer build (AddressSanitizer and UndefinedBehaviorSanitizer) when the slice changes indexing, pointer arithmetic, lifetimes or ownership, and before finishing any slice that adds such code. Any report is a failure.
