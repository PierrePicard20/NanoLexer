# Expression trees are shared between generators with the same name

Status: needs-triage
Category: bug

## Problem

Two `LexerGenerator` instances with the same lexer name share the syntax trees of their expressions: a rule of the second generator is built from the expression that the first generator gave to a rule of the same name. The second generator produces a wrong DFA, without any error.

```cpp
NanoLexer::LexerGenerator g1("lexer");
g1.addExpression("x", "r");
g1.generateLexer();

NanoLexer::LexerGenerator g2("lexer");
g2.addExpression("y", "r");
g2.generateLexer();   // g2's rule r matches "x", not "y"
```

Observed (Debug build, temporary test, removed afterwards): `g2.getDebugString()` is `s0:'x'->accept 1;`.

This matters for any program that builds several lexers with the same name in one process, and for the test suite: most tests in `ErrorMngtTestCase` and others build a `LexerGenerator("test")` with short rule names (`a`, `b`, `c`...), so a test's DFA may depend on which tests ran before it. The tests pass today, but they are coupled.

## Cause

`NanoLexer/NanoLexer.cpp`:

- The trees live in a global map in an anonymous namespace, keyed by lexer name and then by rule name (`addLexerTree` / `getLexerTree`). They are not owned by the `LexerGenerator`.
- `addLexerTree` inserts with `emplace`, which never replaces an existing entry: the first tree registered under a lexer name and rule name wins for the rest of the process.
- `generateLexer()` appends an `EndNode` to the tree it gets from that map. When the tree's root is already a `ConcatNode`, it is modified in place, so each `generateLexer()` call adds one more end marker to the shared tree. Calling `generateLexer()` twice on the same generator gave the same dump in a quick test (`"ab"`), so the visible effect of the extra marker is not established.

## Expected behavior

- A generator's DFA and generated code depend only on that generator's own rules, macros and settings, whatever other generators exist or existed in the process, with the same name or not.
- Calling `generateLexer()` more than once on the same generator does not change the trees it was given.
- A test covers two generators with the same name and the same rule name but different expressions.

## Notes

- Macro trees have the same problem, keyed even more loosely (read from the code, not run): `addMacroTree()` (in `NanoLexer.y`) inserts into the parser's global `mapTree`, keyed by macro name only, with `emplace`. Two generators defining a macro with the same name share the first definition, whatever their lexer names. The fix should cover macros too, with a test.
- Found by the code review of [02-duplicate-context-crashes](02-duplicate-context-crashes.md) (a pre-existing bug, not introduced by that change).

## Comments
