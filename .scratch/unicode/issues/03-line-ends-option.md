# Choose which line ends the generated lexer reads as `\n`

Status: needs-triage
Category: enhancement
Related: [01](01-code-points-beyond-latin1.md), [02](02-decode-utf8-utf16-input.md)

## Problem

`.`, `^` and `$` know only `\n` (glossary: **Line end**). The constructor option `crlfAsNewline` reads `\r\n` as one `\n` ([ADR 0003](../../../docs/adr/0003-crlf-read-as-newline.md)), but programming languages have other line ends:

| Language | Line ends |
|---|---|
| ECMAScript | CRLF, LF, CR, LS (U+2028), PS (U+2029) |
| C# | CRLF, LF, CR, NEL (U+0085), LS, PS |
| Python, C, Rust | CRLF, LF, CR |
| UTS #18 RL1.6 | CRLF, LF, CR, NEL, LS, PS, and also VT and FF |

A JavaScript line comment written `//.*` swallows a U+2028. A description can write `//[^\n\r\u{2028}\u{2029}]*` by hand, but then `^` and `$` still disagree with it.

## Expected behavior

1. The field `bool crlfAsNewline` of the constructor's `Options` struct (introduced by [02](02-decode-utf8-utf16-input.md)) is replaced by a mask `lineEnds` of the line ends read as a single `\n`. Bits: `CrLf`, `Cr` (a `\r` not followed by `\n`), `Nel`, `LsPs`, `VtFf`. Ready-made combinations, including `LineEnds::Uts18` (all of them). Default: none, `\n` only. No backward compatibility is needed (no users yet).
2. As today for `\r\n`, it all happens in `_nl_get()` / `_nl_unget()`: the automaton does not depend on the option, and `.`, `[^\n]`, `\n`, `^` and `$` agree. `_nl_atLineStart()` (which tests the previous position for `\n` today) and `less(n)` (which moves a cut inside `\r\n`) follow the mask.
3. The match string and length keep the original characters.
4. Update [ADR 0003](../../../docs/adr/0003-crlf-read-as-newline.md) (the option becomes a mask; `\r` alone can be a line end) and the glossary entry **Line end**.
5. Document the trap with the same insistence as for `crlfAsNewline`: with a bit on, a rule naming that character (`\r\n`, `\r`, `\u{2028}`, `\f`, ...) never matches it.
6. Tests: each bit, alone and combined, for `.`, `^`, `$`, `less(n)` and `unget()`.

## Notes

- NEL, LS and PS are above U+00FF: their bits are meaningful only once characters are code points, in a `std::u32string` lexer or after input decoding ([02](02-decode-utf8-utf16-input.md)). In a `std::string` lexer the byte 0x85 is a UTF-8 continuation byte, not NEL: once [02](02-decode-utf8-utf16-input.md) decodes the input, NEL is the two positions `C2 85`. With the option `codeUnits` (Latin-1), decide whether the byte 0x85 is NEL.
- [keywords-table 01](../../keywords-table/issues/01-fold-keywords-into-host-rule.md) folds only printable-ASCII keywords, so the mask does not change which keywords are folded; but its tests use `crlfAsNewline` and must be updated with the rename.
- An idea for later: a predefined `\R` (any line end of RL1.6), for descriptions that want to name line ends without the option.
