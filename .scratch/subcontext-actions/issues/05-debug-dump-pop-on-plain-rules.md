# The debug dump of a pushed context prints `->pop` for plain rules

Status: needs-triage
Category: bug
Related: 03

## Problem

In a context other than the main context, `getDebugString()` prints `->pop` for every transition into a final state that has no outgoing transitions, unless the rule pushes a context (it then prints `->push <Context>` since [03](03-push-on-fallthrough-never-pushes.md)). A plain rule, which goes back to the start state of its context, is printed as if it popped.

Example: in a pushed context with rules `a` (plain) and `b` (`%pop`), the dump of `s0` reads `'a'->pop;'b'->pop;`. The expected dump is `'a'->s0;'b'->pop;`. That matches what the accepting-state fallthrough already prints (`else->s0` for a plain rule, `else->pop` for a pop rule).

The generated C++ is correct. `State::printAction` checks the pop set and emits `goto state0;` for the plain rule. Only the dump is wrong, so a DFA-structure test cannot tell a plain rule from a pop rule on that kind of transition.

## Cause

`NanoLexer/LexerBuilder.cpp`, `State::toDebugString`, transition loop: for a transition into a final state without transitions, the branch tested after the push one (`isPush`) checks `pops.size()` (are we in a pushed context?) instead of whether the accepted rule is in `pops`.

## Notes

- Found during triage of [03](03-push-on-fallthrough-never-pushes.md). 03 is now resolved: pushing rules print `->push <Context>` (plus `accept N` in the main context) and are no longer affected. The fix only concerns the plain-rule branch, and it must keep the push branch ahead of it.
- The existing expected dumps seem unaffected. Two DFA-structure tests have pushed contexts: `LexerFixture.Lexer06` and `LexerDebugString.PushingRulesPrintTheirPushedContext` (added by 03). In both, every transition into a final state without transitions that prints `->pop` is a real pop rule (`'/'->pop`, `'>'->pop`, `';'->pop`). `DescriptionReaderTestCase` compares two generated dumps, so both sides change the same way. Run the test suite to confirm.
- Found by reading the code. I did not run a dump to reproduce it.
- Related oddity, not checked: `toDebugString` and `toCpp` both decide "main context" with `pops.size() == 0`. A pushed context with no pop rule would be handled as the main context: since 03, its pushing rules would also print `push <Context> accept N` instead of `push <Context>`.

## Comments
