# Declaring the same context twice crashes generateLexer() instead of raising an error

Status: needs-triage
Category: bug

## Problem

Calling `newContext()` twice with the same name must make `generateLexer()` raise a `NanoLexerException` whose messages include `Duplicate context name : '<name>'`. That works only with `throwEarly`, where `newContext()` itself throws (`ErrorTest.TestDuplicateContext`). With the default `LexerGenerator(name)` (`throwEarly = false`), `generateLexer()` fails an `assert` in a debug build before it reports the error.

```cpp
NanoLexer::LexerGenerator generator("test");      // throwEarly = false
generator.addExpression("a")->setPushContext("C");
generator.newContext("C");
generator.addExpression("b")->setPopAction();
generator.newContext("C");                       // collects "Duplicate context name : 'C'"
generator.addExpression("c")->setPopAction();
generator.generateLexer();   // expected: NanoLexerException with "Duplicate context name : 'C'"
```

Observed in a Debug build:

```
Assertion failed: pair.second, file ...\NanoLexer\NanoLexer.cpp, line 393
```

## Cause

`NanoLexer/NanoLexer.cpp`:

- `LexerGenerator::newContext()` detects the duplicate name and calls `addErrorMessage("Duplicate context name : '...'")`. Without `throwEarly`, the message is only collected, and the new context is still opened under the same name. `contextsData` then holds two entries named `C`.
- In `LexerGenerator::generateLexer()`, the first loop over `contextsData` builds one `LexerContext` per entry with `contexts.emplace(contextName, ...)`, then `assert(pair.second)`. The second `C` is not inserted, so the assert fails.
- Reading the code, a release build would not crash there: `pair.first` points to the first `C`, whose expressions are replaced by those of the second one, and the second loop emits and dumps `C` twice before the collected errors are thrown. This was not run.

## Expected behavior

- Without `throwEarly`, `generateLexer()` throws a `NanoLexerException` whose messages include `Duplicate context name : '<name>'`, along with any other errors collected during the same call. No crash and no `assert`.
- With `throwEarly`, nothing changes: `newContext()` throws at once.
- A test in `ErrorMngtTestCase` covers the default mode, next to `TestDuplicateContext`.

## Notes

- `nanolex` is not affected: `DescriptionReader` rejects a duplicate `%context` itself (`duplicate %context '<name>', already declared at line N`) and does not build the generator.
- Found by the code review of [01-push-to-unknown-context](01-push-to-unknown-context.md), which fixed the same kind of crash for a push to an unknown context. Reproduced with a temporary test on top of that change (Debug build); the temporary test was removed.

## Comments
