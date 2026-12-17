# TypeScript Testing Reference

Read this when the project contains `tsconfig.json`. It applies in addition to the general guidance in `../SKILL.md`.

## Fixtures and Literals

- Use `as const` for shared literal collections where it improves type safety:

  ```ts
  export const TEST_ORDER_IDS = { first: 'order-1', second: 'order-2' } as const;
  ```

- Define `VALID` with `Object.freeze`, which makes it read-only at compile time and immutable at runtime. `Object.freeze` is shallow, so freeze nested objects too.
- Override fields with a spread, and write the input and expected values as separate named constants:

  ```ts
  const VALID = Object.freeze({ id: 'node-1', x: 0, y: 0 });

  it('sets the label', () => {
    const inputLabel = 'My Node';
    const expectedLabel = 'My Node';

    const node = createNode({ ...VALID, label: inputLabel });

    expect(node.label).toBe(expectedLabel);
  });
  ```

## Construct Subjects Through the Public Factory

```ts
// preferred
const node = createNode(VALID);

// avoid: bypasses the factory and couples the test to the interface shape
const node: Node = { id: 'node-1', label: '', x: 0, y: 0, properties: {} };
```

## Types in Tests

- Avoid `any` and broad `as` casts in tests. They hide contract changes the tests should catch.
- Exception: a narrow cast is acceptable when a test deliberately passes wrongly typed input to check runtime validation (for example, `id as string` where `id` is `string | number | null`).
- Do not write runtime tests that check fields exist by name (for example, `toHaveProperty('id')`). The compiler enforces the shape; tests should assert what the code does, not what it is.
- Files that only export interfaces, types, or constants with no logic do not get a spec file.

## Out-of-Range and Missing Values

- Reading past the end of an array, or a missing key of an object or `Map`, returns `undefined` instead of throwing. A test catches it only if an assertion checks the value, so assert exact values, not just that something was returned.
- Enable `noUncheckedIndexedAccess` (and `strict`) in `tsconfig.json`, so that indexed reads are typed `T | undefined` and the compiler makes the code handle the missing case. If the project doesn't enable it, propose it.
- Test the boundaries of indexed code: empty, one element, first, last, and one past the end.
- `arr.at(-1)` returns the last element, and `arr[-1]` returns `undefined`. Test negative indices explicitly where they can occur.
