# Octal escapes are not read

Status: needs-triage
Category: bug
Related: [11](11-quoted-strings-are-not-literal.md) (resolved; found during its review)

## Problem

The README table of supported patterns lists two octal escapes:

| Pattern | Description |
|---|---|
| `\0` | Null character (ASCII 0) |
| `\267` | Character with octal value 267 |

The regex scanner has no octal rule. A backslash followed by a digit goes through the generic escape `\X` = `X`:

- `\0` is the character `0`, not U+0000.
- `\267` is the character `2`, then `6` and `7`: three characters, not U+00B7.

The same holds between quotes (`"\0"`) and inside brackets (`[\0-\37]` is the interval `'0'`-`'3'` followed by `7`). No error is reported. No test, `testgen` lexer, `tests/nl/` description or `example/` rule writes an octal escape (searched 2026-12-21).

## Expected behavior (to decide in triage)

Two ways out:

1. **Implement the octal escapes, as in Lex and flex**: `\` followed by 1 to 3 octal digits (`[0-7]`) is the character with that octal value: `\0` is U+0000, `\12` is `\n`, `\267` is U+00B7. Valid everywhere a character escape is (outside quotes, between quotes, inside brackets, as an interval bound). Open questions:
   - The longest run of up to 3 octal digits is taken (`\1234` is `\123` then `4`), as in flex.
   - The largest 3-digit value is `\377` (0xFF): are `\400`-`\777` an error, or the code point U+0100-U+01FF (flex limits octal to a byte)?
   - `\8` and `\9` stay the generic escape (the characters `8`, `9`)?
2. **Remove the two rows from the README** and keep `\<digit>` = the digit. Then octal is not supported, and `\u{...}` / `\x{...}` / `\xHH` cover every code point.

Option 1 is a silent change of meaning for any rule that writes `\0`-`\7` to mean a digit (none is known). Option 2 changes no behavior.

## Tests

Option 1:

- DFA-structure tests: `\0`, `\12`, `\101` (`A`), `\267`, `\377`; the longest run (`\1234`); between quotes (`"\101"`); inside brackets and as interval bounds (`[\0-\37]`); `\8` and `\9`.
- The decided behavior of `\400`-`\777` (error, with a message, or code point).
- Matching tests on a generated lexer, for each case: a description in `tests/nl/` (listed in `NL_LEXERS`) with one named rule per case, checked with `checkLexemes` on input text, both what must match and what must not:
  - `\0` matches a NUL character (a `std::string` built with its length, as `std::string("a\0b", 3)`) and not `0`;
  - `\12` matches `\n`; `\101` matches `A` and not `1`; `\1234` matches `S4` (`\123` is `S`) and not `S` alone;
  - `\267` matches U+00B7 (the UTF-8 bytes `C2 B7` in a `std::string`, and the code point in a `std::u32string`) and not the text `267`; `\377` matches U+00FF;
  - `"\101"` matches `A` (between quotes);
  - `[\0-\37]` matches each of U+0000, U+0010 and U+001F, and not a space (U+0020) or `7`;
  - `\8` and `\9` match the digits `8` and `9`;
  - if `\400`-`\777` are code points: `\400` matches U+0100.

Option 2:

- Matching tests on a generated lexer that pin the documented behavior: `\0` matches the character `0` and not NUL; `\101` matches the text `101`; `"\0"` and `[\0]` match `0`.

## Notes

- If option 1 is chosen, mention the change in the README (as for the earlier precedence change): a rule using `\0`-`\7` for a digit now matches another character.
- The quoted-strings paragraph of the README (from 11) lists the character escapes kept between quotes: add octal to it if option 1 is chosen.
