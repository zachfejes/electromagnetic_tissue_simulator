# TypeScript TDD Reference

Read this when the project contains `tsconfig.json`. It covers how to run the cycle in TypeScript; test-writing guidance is in the `/testing` skill.

## Red: Compiling Before Production Code Exists

A test that does not compile is not a valid Red result. Add the minimum needed for the test to compile, so that it fails on its assertion:

- Declare the planned API with its real intended signature and types.
- Prefer a stub that returns a type-correct neutral value (an empty array, `undefined` for an optional result, an unchanged input), so the failure is an assertion failure.
- When no neutral value exists, throw `new Error('Not implemented: <name>')`.
- Temporary typed contracts may represent planned production APIs during Red, but keep them narrow and clearly named. Avoid `any` and broad structural casts.
- Keep track of every stub, temporary contract, placeholder method, and Red-phase-only cast. Replace or remove each one before declaring the slice complete (see Verification, step 5).

## Refactor Red Check

- To temporarily revert a behavior, replace the method body with the same kind of neutral stub used in Red, confirm the test fails on its assertion, then restore the implementation.
- The Verification slice revert check works the same way: keep every public signature the slice added and replace each body with a neutral stub, so the tests still compile.

## Verification

- Run the project's type check (often `npx tsc --noEmit`, or the project's documented command) in addition to the tests. Test runners that transpile without type checking can pass code that does not compile.
