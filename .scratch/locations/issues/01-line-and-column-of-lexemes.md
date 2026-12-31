# Give the line and column of the current lexeme (`%locations`)

Status: resolved
Category: enhancement

## Problem

The generated lexer does not know the line and column of its lexemes. Each description counts them by hand in `%state` (`line++` in `tests/nl/NlUserCode.nl`, `testgen/stateLexers.cpp`; `line`, `row` and `nbCharToSubstract` in `tests/nl/NlComments.nl`). This is easy to get wrong: lexemes covering several lines, characters covering several positions, line ends chosen by the option `lineEnds`.

## Expected behavior

### Terms

A **location** is a line and a column (see `GLOSSARY.md`). It is not a **position**, which is an index in the input string. Hence `%locations`, as in Bison, and not `%positions`.

### Turning it on

- `nanolex`: a line `%locations` in the definitions section, without argument. Errors, as for `%keywords_table`: declared twice, or with an argument.
- Library: `LexerGenerator::setLocations(bool on)` and `bool hasLocations() const`.
- Off by default. Without it, the generated header is unchanged. It never changes the automaton nor `getDebugString()`.

### API of the generated lexer

```cpp
struct Location { int line = 1; int column = 1; };   // member type of the lexer class

Location getBeginLocation() const;   // beginning of the lexeme
Location getEndLocation() const;     // just after its last character (excluded end)

XLexer(const String& in, Location start);
XLexer(const String& in, Options options, Location start);
```

- They follow `getMatchString()`: they describe the current lexeme, until the next call to `lex()`. The end takes `less()`, `get()` and `unget()` into account.
- Unknown text has a location, as any lexeme.
- At the end of the input (`eof_`), the beginning and the end are both the location just after the last character.
- Before the first `lex()`, both are the start location.

### Counting

- Lines and columns start at 1.
- A column counts characters, as the rules read them: a UTF-8 sequence, a surrogate pair or an invalid byte is one character. With the option `codeUnits`, a character is a code unit.
- A tab is one character. A BOM too ([ADR 0005](../../../docs/adr/0005-input-decoded-by-code-unit-size.md)): the first lexeme after it is at 1:2.
- A new line starts after each line end read by the lexer: `\n`, plus those of the option `lineEnds`. By default, `\r\n` ends one line, whose last character is the `\r`, and a lone `\r` does not end a line.

### Start location

- The existing constructors start at 1:1. The new ones start at `start`, for a text that is a fragment of a larger one. An assert checks that its line and column are at least 1.
- The start column applies to the first line only: the column goes back to 1 after each line end.
- With a start column greater than 1, the input begins in the middle of a line: a rule `^r` does not match at the beginning of the input. With a start column of 1, it does, as today. So a rule `^r` can match exactly where the column is 1. This is the only effect of the start location on the lexemes; `$` does not depend on it.
- `XLexer lexer(text, {})` is ambiguous in a lexer with `%locations` (checked with MSVC): a compile error, accepted. `{.lineEnds = ...}`, `{.codeUnits = true}` and `{3, 5}` are not ambiguous.

### In the actions

Both accessors are visible unqualified in the actions, as `getMatchString()`.

- Main-context actions, including the default, unknown and eof actions: both are allowed.
- Pushed-context actions, including their `<<UNKNOWN>>`: `getBeginLocation()` is allowed and gives the beginning of the whole lexeme (the `/*` of a comment). `getEndLocation()` fails an assert, because the generated code may already have read the character after the match.
- The caller of `lex()` may call both. The assert must not fire there, although `_nl_inOnMatch` is false.

### Computation

The lexer keeps a current location and advances it on the final text of the lexemes, only when a location is asked for. It is not updated in `_nl_get()`: `_nl_unget()`, `less()`, trailing contexts and rollbacks would all have to restore it, and every character read would cost more.

- The cache (a point of the input and its location) is `mutable` and only moves forward, up to `_nl_start`, which never moves back. All the calls together read the input once for the beginnings.
- The end is computed from the beginning at each call and is not cached, since the action may still move it.
- Two threads may not call the accessors of one lexer at the same time.
- Characters are read with the existing decoding, not with a second decoder. The test of a `\r` looks at the character after it up to the end of the input, even beyond the lexeme.

### Documentation

- README: a section on `%locations` near the line ends, with `setLocations()`. It says that a column is not a displayed width (tabs, wide characters), that a BOM counts, that the start column acts on `^`, and that the accessors are not thread-safe.
- `GLOSSARY.md`: add the new names to **Lexer API**.
- `CLAUDE.md`: a paragraph on locations.
- `.scratch/nanolex-frontend/spec.md`: the directive in the mapping table.

## Tests

The tests also document the feature: a person must be able to read them without the code of the lexer.

- One behavior per test, named after it (`ColumnCountsCharactersNotBytes`, `StartColumnAppliesToFirstLineOnly`).
- The input and the expected locations are written side by side in the test, as literals: `line:column` for the beginning and the end next to the text of each lexeme, not computed values nor bare lists of numbers.
- Small inputs and small `.nl` descriptions, with a comment where the result may surprise (BOM, `\r\n` cut between two lexemes, start column and `^`).
- The checking code goes in a helper, whose failure message shows the lexeme with its expected and actual locations.
- The exhaustive comparison with a reference is a separate test, which does not replace the readable examples.

Cases to cover:

- Reader: `%locations` turns the option on and leaves `getDebugString()` unchanged; errors when declared twice or with an argument.
- Generated lexer (`tests/nl/`), begin and end of each lexeme: several lines, a lexeme covering several lines (pushed context), ignored lexemes in between, unknown text with both recoveries, empty input, end of the input after a `\n` and without one.
- Asking for the location of every lexeme, of some of them or only of the last one gives the same results.
- After `less()`, `get()`, `unget()`, a trailing context and rollbacks in the main and pushed contexts.
- UTF-8 with 1 to 4 bytes and invalid bytes, UTF-16 with surrogate pairs and lone surrogates, `codeUnits`, tab, BOM.
- Each bit of `lineEnds`, including `\r\n` cut between two lexemes, with `None` and with `Cr` alone.
- A reference computed character by character agrees on mixed texts.
- Start location: first line shifted, column back to 1 on the next ones; `^r` at the beginning of the input with a start column of 1 and of 5; both new constructors.
- Death tests in Debug: `getEndLocation()` in a pushed-context action, a start line or column of 0.

## Comments

> *This was generated by AI during a grilling session.*

Decided by the maintainer on 2026-12-31: the name `%locations`; begin and end; columns in characters rather than positions or displayed width, which would need Unicode tables in the generated header and a tab size, and which the caller can derive from the text of the line; line ends of the option `lineEnds`; a computation on demand, behind an option; `getEndLocation()` refused in pushed-context actions; constructors with a start location, whose column acts on `^`; tests readable by a person, as they also document the feature. No ADR: the computation is internal and easy to change.

## Agent Brief

**Category:** enhancement
**Summary:** Add `%locations` / `setLocations()`, which gives the generated lexer `getBeginLocation()`, `getEndLocation()` and constructors with a start location.

**Current behavior:**
The generated lexer gives the text and length of a lexeme, not its line and column.

**Desired behavior:**
See "Expected behavior" above, which is part of this brief.

**Key interfaces:**
- `LexerGenerator::setLocations()` / `hasLocations()` (`include/NanoLexer.h`, `NanoLexer.cpp`).
- `DescriptionReader`: the directive `%locations`, next to `%keywords_table`.
- `lexer_sk/cpp/Lexer.h`: placeholders at the end of existing lines, as `$(KeywordTables)`, so that the header is unchanged without the option. `_nl_afterLineEnd()` returns true at `_nl_begin` whatever the column today.

**Acceptance criteria:**
- [x] `%locations` and `setLocations()` turn the option on; the reader errors are located
- [x] Without the option, the generated headers are identical to the previous ones
- [x] Begin and end are right in all the cases listed in "Tests"
- [x] `^r` matches at the beginning of the input only if the start column is 1
- [x] In Debug, the asserts listed above fire, and `getEndLocation()` does not assert for the caller of `lex()` nor in the eof action
- [x] The tests follow the readability rules of "Tests": each one can be read alone as an example of the feature
- [x] README, `GLOSSARY.md`, `CLAUDE.md` and the frontend spec are updated
- [x] The full test suite passes in Debug and Release

**Out of scope:**
- Displayed width and tab size
- Line and column starting at 0
- The end of the match in a pushed-context action
- Replacing the hand-written counters of the existing tests

## Answer

Done as specified. The code of the locations comes from `locationsCode()` (`NanoLexer.cpp`), through the placeholders `$(Location...)` of the skeleton; the text of each lexeme is read again with `_nl_get()`.

Changed by the maintainer after the implementation, against "Computation" above: the locations are no longer computed only on demand. `lex()` locates the end of each lexeme before moving to the next one, and `getBeginLocation()` returns that value. The end is kept with its point, so a lexeme is read again only once, unless an action moves its end after asking for it.

The fields are declared before the lexer states, so that the initializer of a `%state` member may ask for a location. By default, an unknown lexeme includes the character that stopped the lexer: if it is a line end, the lexeme ends at column 1 of the next line. Tests: `tests/LocationsTestCase.cpp`.
