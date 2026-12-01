# Angular Testing Reference

Read this when the project contains `angular.json`. It applies in addition to the general guidance in `../SKILL.md`.

## File Organization

- Colocate each spec with its source file: `order-list.component.ts` → `order-list.component.spec.ts`.

## TestBed Setup

- TestBed environment initialization belongs in the test runner's global setup file, not in spec files. Do not call `TestBed.initTestEnvironment()` in individual spec files.
- Configure each suite with `TestBed.configureTestingModule()` in an async `beforeEach`.
- Create the component fixture and component instance in that same `beforeEach`.
- Run `fixture.detectChanges()` in `beforeEach` when the test exercises the rendered component or lifecycle behavior.
- Do not create fixtures, component instances, or TestBed modules inside individual tests or helpers called by individual tests. For scenario-specific startup state, use nested `describe` blocks with dedicated `beforeEach` setup, or configure a mocked boundary before fixture creation.
- Treat missing TestBed initialization as a configuration problem to fix before evaluating application behavior.

## Testing Outputs Triggered by Clicks

- Click the real element with native `.click()` on an element queried from `fixture.nativeElement`, using a stable `data-*` hook.
- Assert the output by spying on its `emit` method (`jest.spyOn` with Jest, or the runner's equivalent), not by subscribing to the output.
- Do not use `DebugElement.triggerEventHandler` for click events. It calls the handler directly and bypasses the real DOM event path.

```ts
const emitSpy = jest.spyOn(component.save, 'emit');

fixture.nativeElement.querySelector('button[data-action="save"]').click();
fixture.detectChanges();

expect(emitSpy).toHaveBeenCalled();
```
