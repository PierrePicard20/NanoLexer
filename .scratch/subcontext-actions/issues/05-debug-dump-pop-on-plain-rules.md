# The debug dump of a pushed context prints `->pop` for plain rules

Status: needs-triage
Category: bug
Related: 03

## Problem

In a context other than the main context, `getDebugString()` prints `->pop` for every transition into a final state that has no outgoing transitions, whatever the rule is. A plain rule, which goes back to the start state of its context, is printed as if it popped.

Example: in a pushed context with rules `a` (plain) and `b` (`%pop`), the dump of `s0` reads `'a'->pop;'b'->pop;`. The expected dump is `'a'->s0;'b'->pop;`. That matches what the accepting-state fallthrough already prints (`else->s0` for a plain rule, `else->pop` for a pop rule).

The generated C++ is correct. `State::printAction` checks the pop set and emits `goto state0;` for the plain rule. Only the dump is wrong, so a DFA-structure test cannot tell a plain rule from a pop rule on that kind of transition.

## Cause

`NanoLexer/LexerBuilder.cpp`, `State::toDebugString`, transition loop: the branch for a transition into a final state without transitions tests `pops.size()` (are we in a pushed context?) instead of whether the accepted rule is in `pops`.

## Notes

- Found during triage of [03](03-push-on-fallthrough-never-pushes.md). That issue's brief changes how pushes print (`->push <Context>`) and leaves this line as it is. If both are done, fix 05 after 03 or together with it, so the two changes to `toDebugString` don't conflict.
- The existing expected dumps seem unaffected. `LexerFixture.Lexer06` (the only multi-context DFA-structure test) has a single transition into a final state without transitions, `'/'->pop`, and that rule really pops. `DescriptionReaderTestCase` compares two generated dumps, so both sides change the same way. Run the test suite to confirm.
- Found by reading the code. I did not run a dump to reproduce it.
- Related oddity, not checked: `toDebugString` and `toCpp` both decide "main context" with `pops.size() == 0`. A pushed context with no pop rule would be handled as the main context.

## Comments
