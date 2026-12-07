# Let main-context actions set the bounds of the match string and give text back (`less`, like `yyless`)

Status: needs-triage
Category: enhancement

## Problem

In a generated lexer, the text of a lexeme is fixed by the match: `getMatchString()` is `[start, start + nbRead)`, and the next lexeme starts at `start + nbRead` (`lex()` in `lexer_sk/cpp/Lexer.h` does `start += current.nbRead`). An action can neither:

1. **Restrict the value of the lexeme to part of its text.** For a string literal `"hello"`, the useful value is `hello`, without the quotes. Today the action or the caller must cut the `string_view` by hand, and the caller of `lex()` cannot know how much to cut for each lexeme.
2. **Give back the end of the lexeme, as `yyless(n)` does in Lex.** The lexeme then keeps only its first characters, and the next lexeme starts before the end of the text just matched. Typical uses: a rule matches more than it keeps to decide which lexeme it is (`[0-9]+\.\.` keeps the number and gives `..` back), or a rule recognizes a prefix and lets the other rules lex the rest.

## Expected behavior

Exactly two new members of the lexer state (`struct State` of the skeleton), callable from main-context actions, which run in `onMatch()` once the match is decided.

### `setMatchBounds(int begin, int end)`: the bounds of the match string

- After the call, `getMatchString()` returns `[start + begin, start + end)`, in the action and for the caller of `lex()` until the next call. For `"hello"`, `setMatchBounds(1, getMatchLength() - 1)` gives `hello`.
- It only changes how the `string_view` returned by `getMatchString()` is built. It has no effect on `start`, on `end` (the end of the input), or on `nbRead`, so the lexeme still covers `[start, start + nbRead)` and the next lexeme starts at `start + nbRead`: the closing quote is not read again.
- The bounds are stored as two offsets from `start` (for example `matchBegin`, `matchEnd`), reset to `0` and `nbRead` at each accept, so a lexeme whose action does not call `setMatchBounds` gives the same string as today.
- `getMatchLength()` keeps returning `nbRead`, the length read. The actions that count rows with it (`nbCharToSubstract = getMatchLength()`) are unchanged. The length of the value is `getMatchString().size()`.
- Precondition: `0 <= begin <= end <= nbRead` (an `assert`). A second call replaces the bounds of the first.

### `less(int n)`: give the end of the lexeme back, as `yyless(n)`

- The lexeme keeps its first `n` characters: `nbRead` is decremented to `n`. The next call to `lex()` starts at `start + n`, so the `nbRead - n` characters given back are lexed again. `start` is not modified.
- The bounds of the match string are clamped to the new length (`matchEnd = min(matchEnd, n)`, `matchBegin = min(matchBegin, matchEnd)`), so `less` then `setMatchBounds`, or the reverse, give a string within the lexeme.
- Precondition: `1 <= n <= nbRead` (an `assert`). `n == 0` would match the same text with the same rule forever, because no main-context action can change which rules apply. Lex allows `yyless(0)` because it can be combined with `BEGIN`.
- On a pushing rule, the text given back may include text read by the pushed context. The effects of that context's actions are kept (they are not rolled back), as for any action effect. Document it.
- `saved`, used for rollbacks within one call of `lex()`, is not affected: the call happens after the rollback decision.

### Where the calls are allowed

- Main-context actions only, including the default action and the actions of a pushing rule (run in `onMatch()`), and the eof and unknown actions (for unknown text, `less` gives back part of the unknown run).
- Not in pushed-context actions: there, `get()` reads at `start + nbRead` while the match goes on, and changing `nbRead` would desynchronize the scan. Giving text back inside a pushed context is out of scope. A debug `assert` checks it (for example a flag set by `lex()` around `onMatch()`).
- Not from outside the lexer: after `lex()` returns, the caller only reads the match string.

### Generated code and `nanolex`

- Both members are part of the skeleton: every generated lexer has them, with no option in `LexerGenerator`. A lexer that does not call them behaves exactly as today.
- `getMatchString()` of `State` and of the lexer both use the bounds.
- Document both functions in the skeleton (comment) and in the README, next to `getMatchString()` and `getMatchLength()`.

## Tests

Generated-lexer tests (a `testgen/` or `tests/nl/` lexer), checked with `checkLexemes` and `getMatchString()`:

- a string rule `\"[^\"]*\"` whose action calls `setMatchBounds(1, getMatchLength() - 1)`: `"hello" x` gives the value `hello`, then `x`; `""` gives an empty value; `getMatchLength()` is 7 for `"hello"`.
- a rule `[0-9]+\.\.` whose action calls `less(getMatchLength() - 2)`, beside `[0-9]+\.[0-9]*` and `\.\.`: `1..2` gives `1`, `..`, `2`.
- `less` then `setMatchBounds`, and the reverse, on the same lexeme.
- a pushing rule (comment) whose action gives back part of the text, checking where the next lexeme starts.
- both recovery modes for unknown text (`SkipAttempt`, `SkipOneChar`) with a `less` in the unknown action.

## Notes

- Related: [anchors-trailing-context 01](../../anchors-trailing-context/issues/01-anchors-and-trailing-context.md). The trailing context `r/s` gives `s` back automatically, with the same effect as a `less(length of r)` run before the action. Whichever is implemented second should reuse the mechanism of the first.
- `start` is a member of the lexer and `nbRead` of the state. Only `nbRead` is copied by the save and rollback of the state. This does not matter here, because both calls happen after the rollback.

## Comments

> *This was generated by AI during triage.*

Created on 2026-12-07 at the maintainer's request: "make the string start after the beginning of the lexeme and end before its end" (e.g. the value of `"hello"` is `hello`), and "set the beginning of the next lexeme before the end of the last lexeme found", both using `start` and `nbRead`.

Decided by the maintainer on 2026-12-07: only two functions, `less(n)` (as `yyless`, by decrementing `nbRead`) and `setMatchBounds(begin, end)` (no effect on `start` and `end`, only on how the `string_view` is built).
