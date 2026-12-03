# A pushed context without a pop rule is treated as the main context

Status: needs-triage
Category: bug
Related: 03, 05

## Problem

The DFA code decides whether a context is the main context by checking whether it has pop rules (`pops.size() == 0`), not by what the context is. A pushed context that declares no `%pop` rule would therefore be handled as the main context.

This test appears in at least three places in `NanoLexer/LexerBuilder.cpp`:

- `State::toDebugString`: `isMainContext`, and the `pops.size()` branch of the transition loop (see 05).
- `State::toCpp`: `isMainContext`, passed down to `printAction` and the fallthrough code.
- `LexerContext::bodyToCpp`: `isMainContext`, which decides among other things whether the `state0` / `state0_noread` labels are emitted.

If the context really is handled as the main context, the impact is not limited to the debug dump. The generated method of that context could then:

- call `lexer->accept(id)` and `return true` like the main context instead of returning to its caller the way a pushed context does,
- print `push <Context> accept N` in the dump for its pushing rules (since 03),
- use the main context's failure path.

## Open questions

- Is a pushed context without any pop rule meaningful? It can never return on a match; it could only end by failing, or by an end-of-input rule. If it is meaningless, the fix may be to reject it in `generateLexer()` (and in the `nanolex` reader) with an error rather than to generate code for it.
- If it is valid, what should its generated code look like, and should "main context" become an explicit property of `LexerContext` (for example: it is the first context) instead of being inferred from the pop set?

## Notes

- Found by reading the code during triage of 05. Not reproduced: no dump or generated code was produced for such a context.
- Issue 05's fix must not depend on how this one is resolved; it keeps the current way of deciding the main context.

## Comments
