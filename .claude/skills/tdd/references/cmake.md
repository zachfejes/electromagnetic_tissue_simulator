# CMake, CTest and Clang Coverage TDD Reference

Read this when the project contains a `CMakeLists.txt`. It covers building, running and measuring the cycle with CMake; test-writing guidance is in the `/testing` skill.

## Building

- Prefer the project's documented commands and CMake presets (`CMakePresets.json`), in that order. Use `cmake --list-presets` to see them.
- Configure once per build directory, then rebuild only what the current behavior needs with `cmake --build <dir> --target <target>`.
- Add every new source file to its CMake target in the same step that creates it. A file the build doesn't know about produces linker errors that look like missing code.
- Keep build directories out of the source tree's tracked files.

## Running Tests

- Run the full suite with `ctest --test-dir <dir> --output-on-failure`.
- Use labels to separate test groups when the project defines them (for example `ctest -L unit` or `ctest -L validation`).
- Use `-j <n>` to run tests in parallel only once they are known to be independent.

## Coverage with Clang Source-Based Coverage

- Use the project's coverage preset or command when one exists.
- If the project uses **grcov**, take coverage figures from grcov, not from `llvm-cov report`. grcov reads the same Clang profiles, applies the project's in-source exclusion markers (passed as its `--excl-*` options), and reports **lines, functions and branches**. It reports neither statements nor regions; say so in the report rather than estimating them. Use `llvm-cov show` only to locate uncovered lines and branches.
- Otherwise, use llvm-cov directly:
  1. Configure a separate build directory with Clang and `-fprofile-instr-generate -fcoverage-mapping` for both compile and link flags.
  2. Run the tests with `LLVM_PROFILE_FILE='<dir>/profiles/%p-%m.profraw'` so each process writes its own profile.
  3. Merge the profiles: `llvm-profdata merge -sparse <dir>/profiles/*.profraw -o <dir>/coverage.profdata`.
  4. Report: `llvm-cov report <test-binaries...> -instr-profile=<dir>/coverage.profdata -show-branch-summary -ignore-filename-regex='<tests|_deps|build>'`. Pass every test binary, using `-object` for each binary after the first.
  5. For uncovered lines and branches, use `llvm-cov show ... -show-branches=count -show-line-counts-or-regions` on the files the slice changed.
- llvm-cov reports **lines, functions, regions and branches**. It has no "statements" metric; regions are the closest equivalent. Report regions and say that statements are not reported, rather than estimating them.
- Measure coverage for the application sources only (the library's `src/` and `include/` trees, and app sources), never for tests, fetched dependencies or generated files.
- llvm-cov itself has no in-source exclusion markers; tools such as grcov apply them. The marker names and rules are a project convention, documented in the project's `CLAUDE.md`. Report each exclusion with its justification.
