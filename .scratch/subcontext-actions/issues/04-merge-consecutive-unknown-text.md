# Merge consecutive unknown text into one unknown lexeme

Status: needs-triage
Category: enhancement
Related: 02

## Problem

Before issue [02](02-deferred-action-match-snapshot.md), the generated `lex()` merged consecutive unknown characters into a single unknown lexeme: on `"Hello ***world"` it returned `id "Hello"`, `whitespace " "`, `unknown "***"`, `id "world"`. Issue 02 dropped that behavior ("one unknown lexeme per failed attempt"), so the same input now yields three `unknown "*"` lexemes (see `tests/SimpleLexer1TestCase.cpp`, `TestUnknown1` / `TestUnknown2`).

For a lexer author, one unknown lexeme per run of unknown text is usually what an error message wants ("unexpected `***` at line 3"), and it is what Lex-like tools users expect. With the current behavior, the author has to merge adjacent unknown lexemes by hand outside the lexer.

## How it worked before 02

`lex()` looped on `main_context()` while nothing was accepted, the characters read by the failed attempts piling up in `matchString`. When an attempt finally succeeded, `unget()` gave its characters back, the accumulated text was returned as `unknown_`, and the recognized lexeme was re-lexed at the next call. That relied on `unget()`, `buf` and `matchString`, which 02 removed.

## Proposal (to be decided at triage)

When `main_context()` fails, do not run `onMatch()` right away: apply the recovery (skip the attempt or one character) to a working position, and retry from there. Stop at the first attempt that succeeds or at the end of the input, then:

1. report `[start, start of the successful attempt)` as one `unknown_` lexeme (`getMatchString()` / `getMatchLength()` on that range, `onMatch()` runs the `<<UNKNOWN>>` action once);
2. at the next call, deliver the successful attempt, either kept from the scan (state after it + accepted lexeme) or re-lexed from its start as before 02.

No `unget()` is needed: the input is a string and the position is an iterator.

## Open questions

- **Opt-in or default?** Restore merging as the default, or add it as a choice: a third `%recovery` value (`%recovery merge`), or an orthogonal setting (`%unknown merge|split`) combinable with `attempt` / `char`?
- **Effects of the failed attempts.** With skip attempt, the effects of the actions run by each failed attempt are kept today. When merging, keep them all, or restore the state from before the first failed attempt (as skip one char does)? Keeping them is consistent with skip attempt; undoing them is consistent with "one unknown lexeme = one decision".
- **Keep or re-lex the successful attempt.** Keeping it avoids running the pushed-context actions of that attempt twice (re-lexing after a restore is safe, re-lexing without one double-counts, which is the very bug 02 fixed). Keeping it means storing a pending state + accepted lexeme in the lexer, and deciding whether `onStartLex()` runs again before delivering it.
- **End of input.** A run of unknown text ending at end of input: report it, then `eof_` at the next call (as before 02).
- **Library API.** Matching `LexerGenerator` setter (`setUnknownRecovery` extended, or a new `setMergeUnknown(bool)`), and `DescriptionReader` support with located errors for invalid values / duplicates, like `%recovery`.

## Acceptance criteria (draft)

- [ ] `"Hello ***world"` on `Simple1` yields `unknown "***"` between `whitespace` and `id "world"` when merging is enabled.
- [ ] The `<<UNKNOWN>>` action runs once per merged run, and sees the whole run in `getMatchString()`.
- [ ] A sub-context action run by a failed attempt inside the run is counted once (tested on user data), whatever is decided about keeping or undoing it.
- [ ] The lexeme following the run is delivered with the correct match and its actions' effects counted once.
- [ ] Unknown text at end of input: one unknown lexeme, then `eof_`.
- [ ] `%recovery` (or the new directive) is read by nanolex, with reader tests for valid values, an invalid value and a duplicate.
- [ ] `GLOSSARY.md` (Unknown recovery) updated; the full test suite passes.
