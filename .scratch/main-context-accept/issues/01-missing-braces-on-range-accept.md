# In the main context, an accept on a range of characters has no braces and returns in all cases

Status: needs-triage
Category: bug

## Problem

In the main context, when a transition on a range leads to a final state without transition, the generated code is:

```cpp
if (_nl_c>='0'&&_nl_c<='9') _nl_lexer->_nl_accept((Lexeme)1); return true;
```

Only the accept depends on the `if`: `return true` always runs. The transitions after it are never tried, and when the character is not in the range, the state returns `true` without any accept. The lexer then gives an empty `unknown` lexeme and does not advance, so it gives the same one forever: a loop until `eof_` never ends.

## Reproduction

Run on 2026-12-13 with the Release `nanolex`, on branch `trailing-context`. The bug is older than this branch.

| Rules | Input | Expected | Result |
|---|---|---|---|
| `[0-9]`, `[a-c]` | `1b` | `1`, `b` | `1`, then empty `unknown` lexemes without end |
| `[0-9]`, `[a-c]` | `?1` | unknown text `?`, then `1` | empty `unknown` lexemes without end |
| `[ab]{2}` | `ac` | unknown text | empty `unknown` lexemes without end |

## Cause

`State::toCpp` (`NanoLexer/LexerBuilder.cpp`, lambda `printTarget`) writes `if (<set>) ` and then the output of `printAction`, which must be a single statement. In `printAction`, the branch of a plain rule of the main context writes two: the accept, then `return true;`.

Not affected:
- transitions on single characters (`case 'a':`) and on any other character;
- pushing rules, rules with a trailing context and pushed contexts: their code is a single statement.

## Notes for triage

- Fix: braces around the two statements, at least after an `if`. Adding them everywhere would change the code of all the generated lexers (`case 'a': {...}`).
- Why no test sees it: the tests on the DFA compare debug strings, which are right. A regression test must run a generated lexer, with two ranges in the same state and with an unknown character.
