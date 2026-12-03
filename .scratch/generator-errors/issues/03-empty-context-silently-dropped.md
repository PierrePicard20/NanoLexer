# A context declared without rules is silently dropped, and a push to it is ignored

Status: needs-triage
Category: bug

## Problem

A context declared with `newContext()` but given no rules before `generateLexer()` is never built. It still counts as declared, so a rule pushing it passes the `Unknown context name` check, and its missing pop rule is never reported. `generateLexer()` succeeds, and the generated lexer matches the pushing rule without pushing anything.

```cpp
NanoLexer::LexerGenerator generator("test");
generator.addExpression("a")->setPushContext("C");
generator.newContext("C");          // no rule in C
generator.generateLexer();          // expected: an error; observed: no error
```

Observed (Debug build, temporary test, removed afterwards): no exception, and `getDebugString()` is `s0:'a'->accept 1;`. A rule that really pushes `C` prints `s0:'a'->push C accept 1;`.

## Cause

`NanoLexer/NanoLexer.cpp`:

- `LexerGenerator::generateLexer()` closes the current context (adds it to `contextsData`) only when it has rules. `newContext()` closes the previous context before opening the next one, so only the last declared context can be skipped this way. Its name is in `contextNames`, but no `LexerContext` is built for it.
- The first loop checks a push target against `contextNames`, so `C` is not reported as unknown. The no-pop-rule check runs per built context, so it never runs for `C`.
- The second loop links a pushing rule to its context only when the context was built. Since issue 01 this lookup no longer asserts, so the push is silently dropped.

A context declared without rules before another `newContext()` call is closed, built with no rules, and reported as `Context 'C' has no pop rule (setPopAction())`. Only the last one behaves differently.

## Expected behavior

- A declared context without rules is reported the same way wherever it is declared, whether or not another context follows. It must never be silently dropped while a push to it is accepted.
- The exact message is to be decided during triage. `Context 'C' has no pop rule (setPopAction())` is what a context without rules gets today when it is not the last one; a dedicated message such as "no rule in context" is what `nanolex` reports (`no rule in %context '<name>'`).
- An empty main context (a generator whose rules are all in other contexts, or with no rule at all) is a separate question and is not changed here.

## Notes

- `nanolex` is not affected: `DescriptionReader` reports `no rule in %context '<name>'` itself.
- Found by the code review of [02-duplicate-context-crashes](02-duplicate-context-crashes.md) (a pre-existing bug, not introduced by that change).

## Comments
