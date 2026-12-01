# Jest Testing Reference

Read this when the project has a `jest.config.*` file or `jest` in its `package.json` dependencies. It applies in addition to the general guidance in `../SKILL.md`.

## Imports

- Import Jest globals explicitly from `@jest/globals` in spec files (`describe`, `it`, `expect`, `beforeEach`, `jest`, and so on).
- Treat missing Jest globals as a configuration problem to fix before evaluating application behavior.

## Parameterized Tests

- Use `it.each` / `test.each` for symmetric and cardinality cases (before/after, accepted/cancelled, zero/one/multiple).
- Pass named case objects rather than positional arrays, and use a case field in the test name:

  ```ts
  it.each([
    { name: 'up', direction: 'up', expectedIndex: 0 },
    { name: 'down', direction: 'down', expectedIndex: 2 },
  ])('reorders Item $name', ({ direction, expectedIndex }) => {
    // ...
  });
  ```

- The same applies to invalid-input cases. Write the test name as an action, not with "should":

  ```ts
  it.each([
    { description: 'an empty string', id: '' },
    { description: 'a number', id: 42 },
    { description: 'null', id: null },
  ])('throws ValidationError when id is $description', ({ id }) => {
    expect(() => createNode({ ...VALID, id: id as string })).toThrow(ValidationError);
  });
  ```

## Errors

- `toThrow(SomeErrorClass)` checks the error with `instanceof`. Pass the most specific class the code throws, such as `toThrow(ValidationError)`.
- Use `toThrow(Error)` only when the code throws a plain `Error`; it would also pass for an unrelated `TypeError` caused by a bug.
- Pass a message string or regex to `toThrow` only when the message is a public contract.

## Mocks and Isolation

- Reset spies and mocks between tests, either with `jest.restoreAllMocks()` in `afterEach` or with `restoreMocks: true` in the Jest configuration. Follow whichever the project already uses.
- Use `jest.useFakeTimers()` when timers are a boundary, and restore real timers afterwards.
- Never commit `.only` or `.skip`.
