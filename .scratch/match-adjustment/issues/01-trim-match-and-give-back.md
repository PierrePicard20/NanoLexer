# Let main-context actions give the end of the lexeme back (`less`, like `yyless`)

Status: resolved
Category: enhancement

## Problem

In a generated lexer, the next lexeme always starts at the end of the text just matched: `lex()` (skeleton `lexer_sk/cpp/Lexer.h`) does `_nl_start += current._nl_nbRead`. An action cannot **give the end of its lexeme back, as `yyless(n)` does in Lex**, so that the lexeme keeps only its first characters and the next lexeme starts before the end of the text just matched. Typical uses: a rule matches more than it keeps to decide which lexeme it is (`[0-9]+\.\.` keeps the number and gives `..` back), or a rule recognizes a prefix and lets the other rules lex the rest.

## Expected behavior

One new member of the lexer state (`struct _nl_State` of the skeleton), `less(n)`, with an unsigned parameter, callable from main-context actions, which run in `_nl_onMatch()` once the match is decided. Like `getMatchString()`, it is part of the Lexer API and carries no `_nl_` prefix (ADR 0002).

### `less(n)`: give the end of the lexeme back

`n` is the new length of the lexeme, counted in positions of the input, like `getMatchLength()`. The call does, in this order, with the same behavior in Debug and in Release (the asserts only report the misuse, they change nothing):

1. `assert(n <= _nl_nbRead)`, then `n = min(n, _nl_nbRead)`: a too large `n` gives nothing back.
2. With the constructor option `crlfAsNewline` on, if position `n` falls between a `\r` and the `\n` that follows it (both inside the lexeme), `n` is decremented: the `\r\n` is one character (ADR 0003) and is given back whole, as the trailing context does. Without the option, `\r` and `\n` are two characters and the cut is where asked.
3. `assert(n > 0)`, after the rounding, so that it also catches a lexeme `\r\n` alone with `less(1)`. `n == 0` is still applied: the same rule then matches the same text forever (`lex()` loops), because no main-context action can change which rules apply. Lex allows `yyless(0)` only because it can be combined with `BEGIN`.
4. `_nl_nbRead = n`. The next call to `lex()` starts at `_nl_start + n`, so the characters given back are lexed again. `_nl_start` is not modified. `getMatchString()` and `getMatchLength()` then return the shortened lexeme, in the action and for the caller of `lex()`.

Further rules:

- `less` changes `_nl_nbRead` directly, on purpose: the rule "step back with `_nl_unget()` only" is for the generated reading code, which counts characters; `less` counts positions and handles `\r\n` itself (step 2).
- `_nl_saved`, used for rollbacks within one call of `lex()`, is not affected: `less` runs after the rollback decision.
- A beginning-of-line rule (`^r`) can match at the start of the next lexeme when the text given back starts just after a `\n`: `_nl_atLineStart()` looks at the input, so it needs no change.
- On a rule `r/s`, the action already sees only `r` (`s` has been given back): `less` shortens `r`.
- On a pushing rule, the text given back may include text read by the pushed context. The effects of that context's actions are kept (they are not rolled back), as for any action effect. Document it.

### Where the call is allowed

- Main-context actions: the actions of the rules (including pushing rules), the default action, and the unknown action (`less` gives back part of the unknown text; with *skip one char* the unknown lexeme is one character, so `less` can only keep it whole).
- Not the eof action: the eof lexeme has length 0, so any call fails the `assert(n > 0)`.
- Not in pushed-context actions: there, `_nl_get()` reads at `_nl_start + _nl_nbRead` while the match goes on, and changing `_nl_nbRead` would desynchronize the scan. Giving text back inside a pushed context is out of scope. A debug `assert` checks it (for example a flag set by `lex()` around `_nl_onMatch()`).
- Not from outside the lexer: after `lex()` returns, the caller only reads the match.

### Generated code and `nanolex`

- `less` is part of the skeleton: every generated lexer has it, with no option in `LexerGenerator`. A lexer that does not call it behaves exactly as today.
- Document it in the skeleton (comment) and in the README, next to `getMatchString()` and `getMatchLength()`, including the `\r\n` rounding, the infinite loop on `n == 0`, the pushing-rule case, and that `less` as a member name hides `std::less` for unqualified uses in actions and `%state` code.

## Tests

Generated-lexer tests (a `testgen/` or `tests/nl/` lexer), checked with `checkLexemes` and `getMatchString()`:

- a rule `[0-9]+\.\.` whose action calls `less(getMatchLength() - 2)`, beside `[0-9]+\.[0-9]*` and `\.\.`: `1..2` gives `1`, `..`, `2`.
- `less(n)` with `n == getMatchLength()` changes nothing.
- with `crlfAsNewline` on, a rule `[a-z]+\n` whose action calls `less(getMatchLength() - 1)`: on `abc\r\n` the lexeme is `abc` and the next one starts at `\r`; with the option off, the lexeme is `abc\r` and the next one starts at `\n`.
- a rule `r/s` whose action calls `less`.
- a pushing rule (comment) whose action gives back part of the text, checking where the next lexeme starts.
- both recovery modes for unknown text (*skip attempt*, *skip one char*) with a `less` in the unknown action.

## Notes

- Related: [anchors-trailing-context 01](../../anchors-trailing-context/issues/01-anchors-and-trailing-context.md) (resolved). The trailing context `r/s` gives `s` back in the generated code, with `_nl_unget()`, rule by rule. `less` shares no code with it, but follows the same rule for `\r\n`: it gives back a whole `\r\n`.
- `_nl_start` is a member of the lexer and `_nl_nbRead` of the state. Only `_nl_nbRead` is copied by the save and rollback of the state. This does not matter here, because `less` runs after the rollback.

## Comments

> *This was generated by AI during triage.*

Created on 2026-12-07 at the maintainer's request: "make the string start after the beginning of the lexeme and end before its end" (e.g. the value of `"hello"` is `hello`), and "set the beginning of the next lexeme before the end of the last lexeme found", both using `start` and `nbRead`.

Decided by the maintainer on 2026-12-07: only two functions, `less(n)` (as `yyless`, by decrementing `nbRead`) and `setMatchBounds(begin, end)` (no effect on `start` and `end`, only on how the `string_view` is built).

> *This was generated by AI during triage.*

Triaged on 2026-12-16. Decided by the maintainer:

- `setMatchBounds` is dropped: it complicates the skeleton for little use; the caller can cut the `string_view` of `getMatchString()` itself if needed.
- Names updated to the `_nl_` prefix (ADR 0002).
- `less` is not allowed in the eof action.
- The parameter of `less` is unsigned. A value above `_nl_nbRead` is clamped to `_nl_nbRead`, with `assert(n <= _nl_nbRead)`.
- With `crlfAsNewline`, cutting a `\r\n` in two would break ADR 0003 (one character covering two positions): the cut is rounded down, giving the `\r\n` back whole.
- `n == 0` is applied (infinite loop), with `assert(n > 0)` checked after the rounding. Debug and Release behave the same; the asserts only report the misuse.

## Agent Brief

**Category:** enhancement
**Summary:** Add `less(n)` to the generated lexer state, so that a main-context action can give the end of its lexeme back, as `yyless(n)` in Lex.

**Current behavior:**
The lexeme returned by `lex()` always covers the whole match, and the next lexeme starts right after it. An action can read `getMatchString()` and `getMatchLength()` but cannot shorten the lexeme.

**Desired behavior:**
An action of the main context calls `less(n)`: the lexeme keeps its first `n` positions and the rest is lexed again by the next call to `lex()`. Exact steps, edge cases and where the call is allowed: see "Expected behavior" above, which is part of this brief. In short: `n` above the length is clamped (with an assert); with `crlfAsNewline`, a cut inside `\r\n` is moved before the `\r`; `n == 0` after that is applied but asserted; same behavior in Debug and Release; a debug assert refuses calls from pushed-context actions.

**Key interfaces:**
- `_nl_State` (C++ skeleton): new public member `void less(<unsigned type> n)`, documented in a comment.
- `getMatchString()` / `getMatchLength()` of the state and of the lexer: unchanged, they reflect the shortened lexeme.
- `lex()`: whatever flag the pushed-context assert needs, set around the call to `_nl_onMatch()`.
- README: a section on `less` next to `getMatchString()` and `getMatchLength()`.

**Acceptance criteria:**
- [x] `1..2` with the rule `[0-9]+\.\.` calling `less(getMatchLength() - 2)`, beside `[0-9]+\.[0-9]*` and `\.\.`, gives `1`, `..`, `2`
- [x] `less(getMatchLength())` changes nothing
- [x] With `crlfAsNewline` on, `less(getMatchLength() - 1)` on the lexeme `abc\r\n` gives `abc`, and the next lexeme starts at `\r`; with the option off it gives `abc\r` and the next lexeme starts at `\n`
- [x] `less` in the action of a rule `r/s` shortens `r`
- [x] `less` in the action of a pushing rule gives back text read by the pushed context, and the next lexeme starts at the right position
- [x] `less` in the unknown action works with both unknown recoveries
- [x] In Debug, the asserts fire on `n > getMatchLength()`, on a final length of 0 (including a lexeme `\r\n` alone with `less(1)` and the option on), and on a call from a pushed-context action
- [x] A lexer that does not call `less` has the same generated code as before, apart from the skeleton itself
- [x] The README documents `less`: the `\r\n` rounding, the infinite loop on `n == 0`, the pushing-rule case, and that it hides `std::less` for unqualified uses
- [x] The full test suite passes in Debug and Release

**Out of scope:**
- `setMatchBounds` or any other way to restrict the match string to part of the lexeme (dropped by the maintainer)
- Giving text back from a pushed-context action
- Changing the context from an action (no `BEGIN`), hence no useful `less(0)`
- Calling `less` from outside the lexer

> *This was generated by AI during implementation.*

Implemented (2026-12-16):
- Skeleton: `_nl_State::less(unsigned int n)`, documented in a comment. A lexer member `_nl_inOnMatch`, set by `lex()` around `_nl_onMatch()` (and cleared at the start of each attempt, in case an action threw), lets `less` assert that it runs in a main-context action. `<cassert>` is now included by every generated lexer. The library and `nanolex` are unchanged, so the generated code differs from before only by the skeleton.
- Tests: `tests/LessTestCase.cpp` on the lexers `NlLess`, `NlLessPush`, `NlLessUnknown` and `NlLessUnknownSkipOne` (`tests/nl/`). The asserts are checked with gtest death tests, in Debug only (`n == 0` would loop in Release; in Release, the too-large `n` test checks the clamp instead). A call from outside the lexer is not tested: `current` is private, so only the user code section can reach it, and the same assert covers it.
- README: section "Giving the end of a lexeme back: `less`", after "Windows line ends". CLAUDE.md: `less` noted as the one exception to "never change `_nl_nbRead`".
- Full suite: 358 tests pass in Debug; in Release 354 pass and the Debug-only arena leak test is skipped.
