---
name: testing
description: Use whenever writing, reviewing, organizing, or refactoring tests in any language. Covers behavioral test design, test organization, fixtures, mocking, validation tests, coverage, and test refactoring, with language/framework references loaded on demand.
argument-hint: "[test area or behavior]"
---

Use this skill whenever writing, reviewing, organizing, or refactoring tests. It is an evolving testing knowledge base. The guidance here is language-independent; language- and framework-specific guidance lives in the reference files listed below.

## Language and Framework References

Detect the project's stack from its configuration files, then read **only** the matching reference files before writing or reviewing tests. If several match (for example, Angular with Jest in TypeScript), read each one.

| Signal | Read |
|---|---|
| `angular.json` | `references/angular.md` |
| A `jest.config.*` file, or `jest` in `package.json` dependencies | `references/jest.md` |
| `tsconfig.json` | `references/typescript.md` |
| C++ sources (`*.cpp`, `*.hpp`), or a `CMakeLists.txt` that enables `CXX` | `references/cpp.md` |
| `find_package(GTest`, `GTest::` targets, or `googletest` fetched in the CMake files | `references/googletest.md` |
| A linear-algebra dependency such as Eigen in the build files, or a `PROJECT.md` describing physics, simulation or numerical methods | `references/numerical.md` |

If the repository has no code or build files yet, use the stack that the project's `PROJECT.md` names, and read the references for it.

If no reference matches, follow this skill as written.

## Project Conventions and Commands

- Project-specific conventions (test runner choice, configuration files, setup modules, domain naming) belong in the project's `CLAUDE.md`. When they conflict with this skill, the project's `CLAUDE.md` wins.
- Use the project's own commands for focused tests, the full suite, coverage, type checking, and the build. Find them in the project's `CLAUDE.md` first, then in its package scripts or build configuration.
- Treat test-runner discovery failures, missing test globals, and framework initialization errors as configuration problems to fix before evaluating application behavior.

## Test File Organization

- Every application source file containing application code should have a corresponding test file, placed according to the language or framework convention.
- Files that contain no runtime logic (only type definitions, interfaces, or constants) do not need a test file. They are exercised through the tests of the code that consumes them.
- Group tests by feature or module.
- Use nested `describe` blocks (or the framework's equivalent) for related behavior categories.
- Organize entity operation tests in separate files when the domain has distinct entities, such as:

  ```text
  order-operations
  customer-operations
  invoice-operations
  dataset-validation
  ```

- Use category groups such as `accepted inputs`, `rejected inputs`, `Order data`, `Customer data`, and `ID generation`.
- Keep each test focused on one meaningful behavior.
- Do not combine unrelated assertions into one broad scenario test.
- Prefer several small tests over one test that verifies creation, ordering, identity, state mutation, and serialization at once.
- Before running a new test for the first time, review it to confirm that it maps to one behavior or narrowly related invariant. Do not combine unrelated entity types, confirmation outcomes, mutation outcomes, relationship cleanup, and persistence assertions in one test. Use parameterized tests for symmetric cases such as before/after, accepted/cancelled, and zero/one/multiple.
- Group tests by the operation and entity under test, using clear nested `describe` blocks such as adding, updating, reordering, deleting, assigning, membership, and persistence.
- Keep test names consistent and action-oriented. Use the same grammatical convention for symmetric cases, such as `reorders Item up` and `reorders Item down`, or `moves Item before target` and `moves Item after target`.
- Separate distinct dimensions of a behavior into focused tests. For example, test transfer between collections, placement within the target collection, relationship preservation, cleanup, and persistence independently unless their combination is the behavior under test.

## Behavioral Test Design

- Test observable behavior and domain outcomes, not private implementation details.
- Construct test subjects through the public factory or constructor. Do not hand-build objects that merely satisfy the subject's type; that couples tests to its internal shape.
- Cover the happy path, meaningful edge cases, and expected failure behavior.
- Add a regression test before fixing a confirmed bug.
- Use parameterized tests for meaningful cardinality and boundary cases such as zero, one, and multiple records.
- Test domain invariants explicitly, including:
  - Stable IDs
  - Sequential ordering
  - Immutable input datasets
  - Referential integrity
  - Cleanup of deleted entity references
  - Correct empty and invalid states
- When a requirement applies to every entity, use fixtures containing multiple entities and verify each one, rather than testing only the first instance.
- When testing a collection operation, test more than the first item when the requirement is sequential or general behavior.
- Include both reorder directions and boundary behavior where reordering is supported.
- Test both sides of boolean behavior, such as adding and removing membership.
- When collection elements have stable identities and ordering is not the behavior under test, locate assertions by stable identity rather than position. Reserve `items[0]` and similar positional assertions for tests explicitly verifying ordering, cardinality, or placement.
- When a test verifies ordering, assert ordering and entity identity as separate concerns. Use stable IDs to locate entities and explicit order assertions to verify positions; do not infer identity from array positions.
- Separate existence, displayed content, ordering, and relationship tests.
- For complex user or GUI interactions, create small helpers only when they remove repetitive event setup and improve readability. Keep inputs explicit, avoid hidden assertions or unrelated state mutation, and prefer simple repetition over a fragile helper abstraction.

### UI and DOM Tests

- Minimize coupling to HTML structure. Do not test unconditional element existence merely because an element is present in a template.
- Test DOM output when it represents observable behavior, conditional state, accessibility, user interaction, or meaningful rendered content.
- Prefer public component state or user-facing behavior over incidental selectors and markup structure.
- Prefer stable semantic CSS hooks or explicit `data-*` hooks over coupling to element types such as `th`, `tr`, or `div`.
- Treat semantic UI hooks as part of the component contract when tests rely on them; do not use styling-only classes as test selectors.
- When testing grouped content, associate parent and child elements with stable entity IDs instead of assuming that the child element is nested inside the parent. Tables and accessible layouts may render related headers and cells as siblings.
- When a child component emits an action that a parent handles, test both boundaries: the child emits the correct semantic request, and a parent-level integration test triggers the rendered control and verifies the resulting state change. Do not rely only on direct parent method tests plus isolated child output tests.

## Fixtures and Test Literals

- Avoid magic IDs, names, colors, shorthands, schema versions, and order values.
- Use named constants or clearly named test fixtures for literals.
- Prefix shared test constants with `TEST_` so their test-only purpose is obvious.
- Shared domain literals belong in a test-only file.
- Prefer semantic names such as `TEST_ORDER_IDS.first` and `TEST_CUSTOMER_NAMES.updated` over generic names such as `ID_1` or `VALUE`.
- Do not share mutable object instances across tests.
- Define one minimal valid input per `describe` block, named `VALID`, containing only what is needed to construct the subject. Tests use it as is, or override only the fields under test. Make it immutable so the code under test cannot change it for later tests. `VALID` is local to its `describe`; the `TEST_` prefix is for literals shared across files.
- Write each input and each expected value as its own independently written named constant, even when the value should pass through unchanged. Never assert against the input object, a value read from it (such as `VALID.id`), or the same constant that was passed as input. The code under test may mutate its input, and an assertion that reads from the input would then pass anyway.
- Keep test fixture setup close enough to the test that the behavior remains easy to understand.
- For parameterized behavioral cases, use named case objects containing the inputs and expected outputs. Prefer explicit fields over conditional logic inside assertions.
- Use separate fixture variants when testing special relationships; verify both the special entity and the association of its related records.
- Keep expected error paths and messages local unless they represent a repeated public contract.
- Give every variable, constant, and parameter in tests a descriptive name. No single-letter or opaque abbreviated names, even for short-lived locals. `_` is allowed for an unused parameter.

## State and Immutability

- Test nested mutable collections, not only top-level references.
- Use injected ID generators when deterministic IDs are required.
- Separately test the default ID generators' format or non-empty behavior, if they exist.
- Do not make tests depend on execution order or shared mutable state.

## Mocking and Test Isolation

- Prefer real domain objects and realistic inputs.
- Avoid excessive mocking.
- Mock external boundaries such as browser storage, network calls, timers, randomness, or third-party APIs when those boundaries are not the behavior under test.
- Do not mock the code under test.
- Keep service tests focused on the service's public contract and external boundary behavior. Keep application and component tests focused on user-visible outcomes, state transitions, and event wiring; mock or stub the service boundary rather than re-testing service implementation details.
- Reset spies, mocks, and mutable fixtures between tests.
- Keep tests deterministic and independent of machine-specific state.

## Validation and Error Tests

- Validate an empty dataset as a valid baseline when the domain allows it.
- Group rejection tests by the invalid entity or rule.
- Assert that invalid data produces structured validation errors with useful paths.
- Assert that valid data produces no validation errors.
- Do not assert only that validation fails; verify the relevant error location.
- For thrown errors, assert the most specific error class or error code available. Assert the base error type only when the code throws exactly that type, since any unrelated error would also satisfy it. Assert message text only when the message is a public contract.
- Keep malformed import/document tests separate from valid in-memory model tests when their input shapes differ.

## Coverage and Verification

- Maintain 100% executable statement, line, function, and branch coverage for included application sources.
- Report coverage exclusions explicitly.
- Test-only fixture files may be excluded from application coverage when documented and kept outside production behavior.
- If a line can only be covered by a test with no meaningful assertion, do not write that test. Report the line as dead code to remove.
- Flagged dead code must not be merged into the default branch. A pull request that contains flagged dead code fails.
- Run the nearest focused test after each test or implementation change.
- Run the complete suite and coverage with the project's commands (see Project Conventions and Commands).
- Run the project's type checking and build before completing a testing milestone.
- Do not disable, delete, weaken, skip, or rewrite a test merely to make the suite pass.
- Do not change an assertion to match an incorrect implementation.
- If a test is wrong, stop, explain the issue, revise the test deliberately, and rerun the relevant Red phase.

## Refactoring Tests

- Refactor tests after the focused behavior is green.
- Preserve the behavior being verified.
- Preserve or improve coverage.
- Reduce coupling to implementation details.
- Keep `describe` structure and fixture names clear after refactoring.
- Replace any temporary scaffolding created during the Red phase (see `/tdd`) before declaring the slice complete.
- Re-run the focused suite after refactoring tests, then run the full checks.

## The Mutation Check

Before finishing, mentally mutate the production code; at least one test should fail for each realistic mutation:

- Wrong constant or argument
- Wrong branch handler
- Missing state change or side effect
- Empty or default return
- Missing validation for zero, empty, null/nil, unauthorized, or malformed input

A mutation nothing catches marks the behavior as unprotected — or the test as tautological. If it is unclear whether a mutation would be caught, apply it, run the tests, and then revert it rather than reasoning about it.

- Run applied mutants with a time limit (for example `timeout 300`), since a mutant can make the code loop forever. A hang counts as killed only if it happens every time and you know why.
- A mutant killed only by a crash or a hang, with no assertion failing, is a sign the behaviour has no direct test, or that the language let an invalid access go unchecked. Rerun it under the project's checked build (see Invalid Access and Undefined Behaviour). If the checked build reports it clearly, the kill counts; also consider adding a test that fails on an assertion.

## Invalid Access and Undefined Behaviour

A bug such as an out-of-range index, a read of freed or uninitialised memory, or a signed overflow is only caught reliably if the language or a tool checks for it. Know which kind of language you are in:

- **Checked, loud** (Java, C#, Go, safe Rust, Kotlin, Swift): an invalid access raises an exception or panics every time. Tests catch it like any other failure. Data races are the exception; use the race detector where one exists (Go `-race`, Java/Kotlin thread-safety tooling, Rust's Miri or loom for `unsafe`/concurrent code).
- **Checked, silent** (JavaScript and TypeScript, Python's negative indices, Lua): some invalid accesses return a value instead of failing (`arr[10]` is `undefined`; `xs[-1]` is the last element). The test fails only if an assertion notices the wrong value. Turn on the stricter checks the language offers (for example TypeScript's `noUncheckedIndexedAccess`) and write tests at the boundaries: empty, first, last, one past the end.
- **Unchecked** (C, C++, Objective-C, Zig in release modes, `unsafe` Rust, Fortran without bounds checking): an invalid access is undefined behaviour. The program may crash, hang, return garbage or pass by luck, and the result can change with the compiler, flags or memory layout. A passing test proves nothing about it. Run the tests in a build that turns these into deterministic failures: library assertions (hardened standard library) in every test build, and a sanitizer build (AddressSanitizer, UndefinedBehaviorSanitizer, and MemorySanitizer or ThreadSanitizer where relevant). The language reference describes the details.

In every kind, a test must fail on an assertion or a reported error, never only because the program happened to crash.

## Warning Signs

If a test shows any of these, fix or delete it before finishing. If you keep one, report it and explain why.

- Setup and assertion share the same object or constant, or the expected value is read from the input, guaranteeing equality
- The test can fail only through a crash, uncaught exception, or missing selector
- A mutant is killed only by a crash or hang that the project's checked build has not confirmed (see The Mutation Check)
- The test fails on every intentional change, never on accidental breakage
- Expected values are computed (by loops, builders, helpers, or the code under test) rather than written out. Looping over entities to check each one is fine, as long as each expectation is written out rather than computed.
- The test greps source text, or asserts a removed symbol stays removed
- The test checks framework or library behavior and would still pass if your code were deleted
- The test exists for coverage, checking no side effect or outcome
- An assertion checks the mock's own output (such as a test ID the mock renders), or fails if you remove the mock
- A method is called only from test files once the slice is complete
- Mock setup is more than half the test, or you can't explain why the mock is needed
- Mocking "just to be safe"

## Evolving This Skill

When a new testing convention is established or a repeatable failure mode is discovered, record it in the right place:

- **Language-independent:** add it to this file.
- **Language- or framework-specific:** add it to the matching file in `references/`. Create a new reference file and add a row to the lookup table if none matches.
- **Project-specific** (commands, configuration files, domain naming): add it to the project's `CLAUDE.md`, not to this skill.

Prefer concise rules backed by examples. Keep execution sequencing in `/tdd`; keep test-writing knowledge here.
