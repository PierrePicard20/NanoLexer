# In a pushed context, the last character of a multi-character match is matched again

Status: resolved
Category: bug

## Problem

In the C++ code generated for a context other than the main context, when a rule of several characters matches and its final state has no transition, the code jumps to `state0_noread` instead of `state0`. The character that ended the match has already been read by `get()` and belongs to the match, but it is dispatched again as the first character of the next match.

Without actions, this does not show in the text: `matchString` is not affected (`get()` is not called again). It does change what matches, and with actions it runs an action twice.

Found while working on [01-subcontext-actions-dropped](../../subcontext-actions/issues/01-subcontext-actions-dropped.md): once the action of the `\n|(\r\n)` rule of context `Comment` is emitted, `\r\n` counts two lines (the `\n` matches once as part of `\r\n`, then once alone). The acceptance criterion of that issue on `\r\n` line counting depends on this bug.

## Reproduction

`Comments` lexer of `testgen` (`testgen/cMultilineCommentLexer.cpp`), context `Comment`:

```
\n|(\r\n)        { line++; row = 1; nbCharToSubstract = getMatchLength(); }
[^\*\r\n]+
\*[^\/\r\n]
\*\/             pop
```

Generated code (`<build>/tests/generated/CommentsLexer.h`, method `Comment()`), after the fix of issue 01 of subcontext-actions:

```cpp
        state2:
            c = get(); if (c==Traits::eof()) return false;
            switch (c){
            case '\n': {line++; row = 1; nbCharToSubstract = getMatchLength();goto state0_noread;}
            }
```

`state0_noread` dispatches the same `\n` again, which matches the first rule a second time. `state1` (`\*[^\/\r\n]`) does the same: `default: if (...) goto state0_noread;`.

## The automaton itself is correct

Dump of the context (`getDebugString()`):

```
s0:'*'->s1;'\r'->s2;'\n'->pop;}'\n','\r','*'{->s4;
s1:'/'->pop;}'\n','\r','/'{->pop;
s2:'\n'->pop;
s4:}'\n','\r','*'{->s4;else->s0;
```

The states and their accepted rules are right: from `s2`, `\n` leads to the final state of rule 1; from `s1`, `*x` leads to the final state of rule 3. (The `->pop` everywhere is misleading, see "Why tests did not catch it".) The defect is in the C++ emission, not in the position-set construction.

## Cause

`State::printAction` in `NanoLexer/LexerBuilder.cpp` (branch "plain rule" of a non-main context, around lines 252-258):

```cpp
scode << "goto " << ((GetId() == 0) ? "state0;" : "state0_noread;");
```

The target depends on the *source* state (`GetId() == 0`), whereas it should depend on whether `c` belongs to the match. In `printAction`, the next state is final with no transition, so `c` is always part of the match: the jump should always go to `state0` (read the next character).

The only place where `state0_noread` is legitimate is the fallthrough at the end of `State::toCpp` (around lines 428-438): an accepting state with transitions, where the character just read does not continue the match and must start the next one.

### Probable origin: label availability

No git history before the initial "add sources" commit (2021), so this is inferred from the code:

- The `state0:` label is only emitted for state 0 when `IsRecursiveState() || (!isMainContext && HasNextStateAsAcceptState())` (`LexerBuilder.cpp` around line 300).
- `state0_noread:` is emitted whenever the context has a rule that does not pop (`withNoread`).
- So for a context like `ab` / `cd %pop`, `s0` has no transition to a final state and no `state0:` label: a `goto state0` from `s1` would not compile. `state0_noread` is a label that always exists, but it re-dispatches `c`.
- The push branch of the same function (`if (Ctx()) goto state0; else ...`) uses `goto state0` unconditionally and relies on the same label rule.

A fix must make sure `state0:` is emitted whenever a `goto state0` targets it.

## Why tests did not catch it

`State::toDebugString` (`LexerBuilder.cpp` around lines 175-178):

- In a non-main context, every transition to a final state prints `->pop`, whether the rule pops or not (e.g. `'\n'->pop` above, although rule 1 does not pop).
- The fallthrough of an accepting state prints `else->s0`, without telling `state0` from `state0_noread`.

The DFA-structure tests (`LexerFixture`) cannot see the difference. A test on a generated lexer with an action in a pushed context (or on what matches) is needed.

## Impact of a fix on existing lexers

Today, `**/` closes a comment only thanks to the re-dispatch: `**` matches `\*[^\/\r\n]`, then the second `*` is dispatched again and `*/` pops. This holds for the `Comment` context of:

- `Comments` (`testgen/cMultilineCommentLexer.cpp`): `\*[^\/\r\n]`
- `NlComments` (`tests/nl/NlComments.nl`): `\*[^\/\r\n]`
- `Cpp` (`testgen/cppLexer.cpp`): `\*[^\/]`

With a `goto state0`, these rules behave as in Flex with the same rules: `**` matches rule 3, `/` matches `[^\*\r\n]+`, and the comment is not closed. What `**/` should do after the fix has to be decided with it.

## Unrelated finding

In the duplicate-state merge loop of `LexerContext::ComputeLexer` (`LexerBuilder.cpp` around line 562), `changed = state->replace(oldState, newState);` overwrites `changed` instead of `changed |= ...`, so the simplification loop may stop early. Not investigated further.

## Comments

> *This was generated by AI during triage.*

Reproduced (`CommentsLexerTest.LineAndRowAreTrackedThroughMultilineComment`: `\r\n` counted two lines), then fixed.

- `State::printAction` (`NanoLexer/LexerBuilder.cpp`): after a match that does not pop, a sub context always jumps to `state0` (the last character belongs to the match). `state0_noread` stays only on the fallthrough of an accepting state with transitions.
- `LexerContext::bodyToCpp` computes which state-0 labels the code of a sub context targets (`state0` after a non-popping match or a push, `state0_noread` on a fallthrough) and passes them to `State::toCpp`, so a `goto` never targets a missing label and no unused label is emitted. `State::HasNextStateAsAcceptState` was removed.
- Decision on `**/`: Flex semantics. The `Comment` contexts of `Comments`, `NlComments` and `Cpp` now use the classic rules `\*+[^\*\/...]` and `\*+\/ %pop`, so `**/`, `***/` close the comment and `**b` stays inside it. Covered by `CommentsLexerTest.StarsBeforeClosingSlashCloseTheComment`, `CppLexerTest.StarsBeforeClosingSlashCloseTheComment` and `NanolexTest.CommentsLexerMatchesTestgenVersion`.
- Unrelated finding fixed as well: `changed |= state->replace(...)` in `LexerContext::ComputeLexer`.

`State::toDebugString` still prints `->pop` for every transition to a final state of a sub context and `else->s0` for both labels; not changed.
