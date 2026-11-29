# Pushing a context that does not exist crashes generateLexer() instead of raising an error

Status: needs-triage
Category: bug

## Problem

A rule that pushes a context no `newContext()` defines must make `generateLexer()` raise a `NanoLexerException` whose message names the context (`Unknown context name : '<name>'`). That works only with `throwEarly`. With the default `LexerGenerator(name)` (`throwEarly = false`), `generateLexer()` crashes before it reports the error: an `assert` fails in a debug build, and a release build has undefined behavior.

```cpp
NanoLexer::LexerGenerator generator("test");      // throwEarly = false
generator.addExpression("a")->setPushContext("Missing");
generator.generateLexer();   // expected: NanoLexerException "Unknown context name : 'Missing'"
```

## Cause

`NanoLexer/NanoLexer.cpp`, `LexerGenerator::generateLexer()`:

- The first loop over `contextsData` detects the unknown context and calls `addErrorMessage("Unknown context name : '...'")`. With `throwEarly` this throws at once, which is what `ErrorTest.TestUnresolvedContext` covers. Without it, the message is only recorded in `errorMessages` and generation goes on.
- The second loop, which links the pushed contexts (`addPushContext`), runs `contexts.find(pushedContextName)`, then `assert(iter != contexts.end())`, then dereferences the iterator. The context is not there, so the code dereferences `end()`.
- The collected errors are thrown only at the end of `generateLexer()` (`if (!errorMessages.empty()) throw NanoLexerException(errorMessages);`), which is never reached.

## Expected behavior

- Without `throwEarly`, `generateLexer()` throws a `NanoLexerException` whose messages include `Unknown context name : '<name>'`, along with any other errors collected during the same call. No crash and no `assert`.
- With `throwEarly`, nothing changes: the exception is thrown at the first error.
- A test in `ErrorMngtTestCase` covers the default mode, next to `TestUnresolvedContext`.

## Notes

- `nanolex` is not affected: `DescriptionReader` checks `%push` targets itself (`unknown context 'Foo' in %push`) and does not build the generator when that check fails.
- Found by the code review of [subcontext-actions 03](../../subcontext-actions/issues/03-push-on-fallthrough-never-pushes.md). The bug predates that change. Since then, the debug dump is also built in the second loop, but the crash was already there.
- I found this by reading the code and did not run it.

## Comments
