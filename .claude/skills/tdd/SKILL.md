---
name: tdd
description: Use before writing any application code (features, bug fixes, behavior changes); do not implement application code without it. Drives a fully defined vertical slice through Red -> Green -> Refactor cycles with verification. Not for documentation-only, formatting-only, or configuration-only changes.
argument-hint: "[vertical slice or requirement]"
---

Use a test-first development workflow for all application code changes. This skill governs execution flow, complete vertical-slice coverage, and verification. Consult the `/testing` skill for test-writing conventions and best practices.

Requested slice: **$ARGUMENTS**

If no slice is given above, take it from the user's request.

## Hard Rules

- Do not write production implementation for any behavior in the vertical slice before the test for that behavior has been written and has failed for the right reason (see Red, step 3).
- Do not begin the cycle until the vertical slice is fully defined (see Before You Start).
- Do not alter a test during the Green phase.
- Work one behavior at a time. Finish its Red -> Green -> Refactor cycle, and commit it, before writing the test for the next behavior. Never write the tests for several behaviors first and then implement them together: a test is only evidence when it fails against the code the earlier cycles left, and implementation written for a batch of tests is not driven by any one of them.
- If a test cannot be written first, explain the specific blocker, stop, and ask the user how to proceed. Do not work around it on your own.

## Language and Framework References

Detect the project's stack from its configuration files, then read **only** the matching reference files before starting the cycle. If several match, read each one.

| Signal | Read |
|---|---|
| A `jest.config.*` file, or `jest` in `package.json` dependencies | `references/jest.md` |
| `tsconfig.json` | `references/typescript.md` |
| C++ sources (`*.cpp`, `*.hpp`), or a `CMakeLists.txt` that enables `CXX` | `references/cpp.md` |
| `CMakeLists.txt` | `references/cmake.md` |
| `find_package(GTest`, `GTest::` targets, or `googletest` fetched in the CMake files | `references/googletest.md` |

If the repository has no code or build files yet, use the stack that the project's `PROJECT.md` names, and read the references for it.

If no reference matches, follow this skill as written. Use the project's own commands for tests, coverage, type checking, and the build, from the project's `CLAUDE.md` first, then its package scripts or build configuration.

## Before You Start

1. **Check applicability.** For documentation-only, formatting-only, or configuration-only changes with no runtime behavior, explain why a behavioral test is not applicable, run the relevant validation checks, and do not use the cycle below.
2. **Check for a test framework.** If the repository does not yet have one, determine the intended framework from the project setup and establish the smallest appropriate test foundation before implementing feature behavior. Do not add speculative test infrastructure unrelated to the requested slice.
3. **Read the project's source of truth.** If the project has a `PROJECT.md` (its architecture, requirements, decisions log, and milestone tracking), read it in full. The slice must align with its requirements, architecture, and recorded decisions.
4. **Fully define the vertical slice.** Inspect the existing implementation, tests, project documentation, and test conventions. The slice is fully defined only when you can state:
   - every behavior the slice must have, including edge cases and error handling
   - the acceptance criteria for each behavior
   - what is explicitly out of scope

   If any of these are ambiguous or unknown, ask the user and wait for answers. Record the answers in the `PROJECT.md` decisions log. Do not write any test or production code until the slice is fully defined.
5. **Identify the impacted code.** List the specific components, services, models, and functions that will be created or modified.
6. **State the planned design.** Write out the intended design: what changes in each impacted file and why, the interfaces and method signatures, the data flow, and any trade-offs. Continue without waiting for approval. If the design would depart from the architecture or decisions in `PROJECT.md`, stop and ask the user first.
7. **Write the behavior list.** Turn the definition into an ordered list of behaviors, simplest first. This list becomes the requirement-to-test mapping in the final report. Each cycle below takes the next behavior from the list.
8. **Run a baseline.** Run the nearest relevant test target (defined below) and record any tests that already fail. Report pre-existing failures to the user. From here on, only new failures count against the cycle.

**Nearest relevant test target:** the test file(s) covering the modules touched by the current behavior, or the smallest test project or target that contains them.

## Core Workflow

Repeat Red -> Green -> Refactor -> Commit for each behavior on the list, one behavior at a time, until every behavior is covered. A cycle covers one behavior: one test, or one parameterized test whose cases all exercise the same rule.

### Red

1. Take the next behavior from the behavior list.
2. Write or update the test for that behavior, and only that behavior: do not write tests ahead for later items on the list. Group tests by feature or domain behavior, and have each test cover one meaningful behavior.
3. Run the new or affected test and confirm that the failure is caused by missing or incorrect production behavior. Quote the failing output.
   - A syntax error, missing test module, broken test configuration, or unrelated environment failure is not a valid red result; resolve or report that problem first.
   - In typed languages, you may add the minimum stub, signature, or placeholder needed for the test to compile. The test must still fail on its assertion, not on compilation. Keep track of every stub so it can be replaced or removed during Verification.
   - A do-nothing stub (no throw, no side effect, an empty or default result) already passes a test whose correct outcome is that nothing happens, such as a validator accepting valid input. For such a test, make the stub do the opposite (always throw, always report a problem) and confirm the test fails against it.
   - Order the behaviour list so each test can fail against the code as it stands: an earlier cycle's minimal code (a new check put in the simplest place, a range not yet narrowed) is often what a later test fails against.
   - A few tests cannot fail against honest minimal code: a test that an existing check still wins over a new one, or a boundary value just outside a rejected range that the simplest correct code already accepts. Only when no ordering of the behaviour list makes such a test fail first, show it failing against a named mutation instead (for example, the new check moved ahead of the old one, or the range widened by one) and record the mutation for the report. Never write deliberately wrong production code to stage a red.

### Green

Proceed to this phase only when Red is complete.

1. Implement only the behavior needed to make the new or affected test pass. Do not implement behavior that no test requires yet.
2. Do not alter the test. If you find that the test itself is wrong, stop, explain why, and return to Red, step 2. Do not fix the test from within Green.
3. Run the nearest relevant test target and quote the passing output.

### Refactor

Proceed to this phase only when the new or affected test passes and the nearest relevant test target has no new failures.

1. Refactor the production code to improve quality and style if warranted. Skip this step if nothing would improve.
2. Run the nearest relevant test target and confirm it is still green.
3. Refactor the tests if warranted to reduce coupling to the implementation, such as tests that assert internal state or specific call sequences rather than observable behavior. Do not weaken assertions, reduce coverage, or change what a test verifies. Do not change production behavior or expand scope in this phase.
4. If any test was changed, perform a red check on each changed test:
   1. Temporarily revert or stub the production change for that behavior.
   2. Run the test and confirm it fails for the right reason (as in Red, step 3).
   3. Restore the production change.
   4. Run the test again and confirm it passes.
5. Do not move on to the next behavior until the tests and production behavior are both stable.

### Commit

Proceed to this phase only when Refactor is complete and the nearest relevant test target is green.

1. Commit the cycle as one commit: the test, the production code that made it pass, and any refactor. The commits are the evidence that the work was done test-first, one behavior at a time: a reviewer can check each cycle on its own. Every commit also builds and passes its tests, so the history can be bisected.
2. Name the behavior in the commit subject. In the body, quote the Red result in a line or two (the failing assertion, or the named mutation the test failed against), and say what Green added.
3. Do not commit a failing test on its own, and do not fold several cycles into one commit.
4. Work done after the cycles gets its own commits: a test strengthened by the mutation check (with its red check), stub or scaffolding removal, documentation, and project-tracking updates.
5. If the project's instructions forbid commits, or the work is not in version control, skip this phase and list the cycles in the report instead.

## Testing Guidance

Apply the `/testing` skill when designing, reviewing, refactoring, or organizing tests. Keep this skill focused on when and how development proceeds rather than duplicating test-writing guidance.

## Implementation Guidelines

- Keep the change as small as possible while satisfying the current test.
- Preserve existing public behavior unless the requirement explicitly changes it.
- Keep types, domain boundaries, and error handling explicit.
- Update related tests when a public contract intentionally changes.
- Keep documentation consistent with meaningful behavior or technical decisions.

## Verification

After every behavior on the list is covered:

1. Run the nearest relevant test target.
2. Run the full test suite.
3. **Slice revert check.** Temporarily revert all production code changes for the slice, keeping the test files. In typed languages, revert to the Red-phase stubs rather than removing the code, so that tests fail on assertions rather than compilation. Run the tests and confirm that every new test fails.
   - If a new test passes only because its expected value happens to equal a stub's neutral return value, change that stub's return value for this check and confirm the test fails.
   - **Opposite stub.** A do-nothing stub cannot fail a test whose correct outcome is that nothing happens, such as a validator accepting valid input or a function leaving its input unchanged. When the slice has such tests, run the check a second time against an opposite stub that always does the thing (always throws, always reports, always changes the input), and confirm each of those tests fails against it. Every new test must fail against at least one of the two stubs; a test that passes against both does not target the implementation.
   - A test that passes against both stubs is acceptable only if its Red step failed against the code as it then stood or against a recorded mutation (see Red, step 3).
   - If a new test still passes against the reverted code, it does not target the implementation. Rework it until it fails.
   - Restore all production changes and confirm every test passes again.
4. Run the `/testing` mutation check across the slice.
5. Run coverage checks and apply the thresholds and exclusions defined by the `/testing` skill. Report measured coverage and exclusions explicitly.
6. Run the project's type checking, linting, formatting, and build commands when configured.
7. Review the final diff for untested behavior, accidental scope expansion, and unrelated changes. Compare it against the impacted-code list. Search for and remove temporary test contracts, placeholder methods, Red-phase-only casts, and other scaffolding that should not remain now that the production API exists.
8. Search for production methods that are called only from test files. Wire each one into the production code path the slice requires, or remove it.
9. Confirm that no flagged dead code remains. Flagged dead code must not be merged into the default branch.
10. Update `PROJECT.md`, if the project has one: check off completed requirements, add any decisions made during the slice, and update the current state and milestone tracking.

## Report

- The cycle commits, one per behavior, in order (or, where commits were not possible, the cycles in order).
- The complete requirement-to-test mapping for the vertical slice (from the behavior list).
- Which tests were added or changed.
- The behavior each test verifies.
- Pre-existing failures found in the baseline run.
- The slice revert check result against each stub used (do-nothing and, where needed, opposite), including any tests that had to be reworked.
- Each test whose Red step used a mutation, and the mutation.
- Which focused and full checks passed or failed.
- Measured line, branch, function, and statement coverage. If the coverage tool does not report a metric, say so rather than estimating it.
- Any dead code flagged, and whether it was removed.
- What was updated in `PROJECT.md`.
- Any checks that could not be run and why.
