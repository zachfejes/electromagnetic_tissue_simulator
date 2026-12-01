# Jest TDD Reference

Read this when the project has a `jest.config.*` file or `jest` in its `package.json` dependencies. It covers how to run the cycle with Jest; test-writing guidance is in the `/testing` skill.

## Running the Nearest Relevant Test Target

- Prefer the focused-test command in the project's `CLAUDE.md`, if one is documented.
- Otherwise, run a single file with `npx jest path/to/file.spec.ts`, or a single test with `npx jest path/to/file.spec.ts -t "test name"`.
- Never use `--watch` or `--watchAll`; they wait for input and never exit.
- Focus tests from the command line, never with `.only`. Never commit `.only` or `.skip`.
- If the Jest configuration enables coverage by default, add `--no-coverage` to runs during the cycle for speed. Coverage is measured during Verification.
- Add `--runInBand` when debugging test isolation or confirming that results don't depend on parallel execution.

## Red

- A valid Red failure is an `expect(...)` assertion failure.
- `Cannot find module`, `SyntaxError`, a TypeScript compile error, or `TypeError: ... is not a function` is not a valid Red result. Add the minimum stub (see `typescript.md` when applicable) and run again.

## Refactor Red Check

- Temporarily replace the production implementation for the behavior with a stub (see `typescript.md` when applicable), confirm the test fails on its assertion, then restore the implementation and confirm it passes.

## Coverage

- Prefer the project's coverage command. Otherwise run `npx jest --coverage`.
- `--coverageReporters=text-summary` prints statements, branches, functions, and lines in a compact form for the report.
