# Rules cannot match characters beyond U+00FF

Status: resolved
Category: enhancement

## Problem

The generated lexer already runs on wide strings: it is a template over any `std::basic_string`, reads characters with `Traits::to_int_type`, and `tests/LexerStateTestCase.cpp` lexes a `std::wstring` holding `中` (U+4E2D). But the generator only knows 8-bit characters, so no rule can name a character above U+00FF:

- `CHARSET_TYPE` is `unsigned char` (`NanoLexer/LexerTreeNode.h:48`): `Interval`, `MultiInterval` and `MultiAntiInterval` hold bounds in 0-255.
- `\x` takes exactly two hex digits (`NanoLexer/NanoLexer.y:212`); there is no `\u` / `\x{...}` escape (`\u` is the letter `u`, through the generic `\\.` rule of `NanoLexer.l`).
- The expression is parsed as a `const char*` (`parseString` in `NanoLexer/shared.h`) and each byte is one character: `é` written in UTF-8 in a rule is the two characters `\xC3\xA9`, which matches the UTF-8 bytes in a `std::string` lexer but never `é` in a `std::u32string` lexer.
- The predefined classes (`\w`, `\d`, `\s`, `[:alpha:]`, ...) are ASCII-only (`LexerTreeNode.cpp`, `getWordSet()` and following).
- `char2stringExpr(unsigned char)` (`LexerTreeNode.cpp:37`) emits the character literals of the generated code: it cannot print a value above 255.

Today a character above U+00FF can only be matched by a negated set or by the `default` branch of a state, as `[^*]` does in the `Comment` context. A rule such as "an identifier is a Unicode letter followed by letters or digits" cannot be written.

Why it is worth doing: the generated lexer is a directly-coded DFA whose transitions test intervals (`c>=min&&c<=max`), so its size depends on the number of intervals, not on the size of the alphabet. Unlike a table-driven lexer (Flex: 256-column tables, Unicode only as UTF-8 byte automata), it can work on code points directly. Only the generator side is missing.

**Target**: lexers of programming languages. Where a Unicode convention and the needs of a programming-language lexer disagree, the latter wins (see [ADR 0004](../../../docs/adr/0004-predefined-classes-stay-ascii.md)). NanoLexer has no users yet: no backward compatibility is required.

## Expected behavior

1. Characters are code points: `CHARSET_TYPE` becomes `char32_t` (range 0-0x10FFFF), through the set algebra, the parser's `character` value and `char2stringExpr`. A single constant (`MAX_CHAR` = 0x10FFFF) is the upper bound everywhere.
2. Code point escapes `\u{H...}` and `\x{H...}`: 1 to 6 hex digits, at most 10FFFF; a larger value is a parse error. Usable in and out of brackets, including as range bounds (`[\u{4E00}-\u{9FFF}]`).
   - `\xHH` (exactly two hex digits) keeps its meaning.
   - `\u` not followed by `{`, a `{` without a valid hex value, or a missing `}` is a parse error (no more silent `u`).
   - No `\uHHHH` form, no multi-value form (`\u{3B1 3B3}`).
   - Surrogate code points `\u{D800}`-`\u{DFFF}` are accepted, as isolated code units: `\u{D83D}\u{DE00}` is two characters, not U+1F600 (UTS #18 RL1.1). This is what a `std::wstring` lexer on Windows reads today.
3. Non-ASCII characters in an expression are read as UTF-8 and give one code point each: `é` in a rule is U+00E9. Invalid UTF-8 in an expression is a parse error. Neither the expressions nor the input are normalized: a decomposed `é` (U+0065 U+0301) in a rule is two code points and does not match a precomposed `é` (document it; recommend `\u{E9}` when in doubt).
4. Complements are taken over 0-0x10FFFF: `[^...]`, `\W`, `\D`, `\S`, and `.`, which stays "any code point but `\n`".
5. `\w`, `\d`, `\s` and the POSIX classes keep their ASCII definitions ([ADR 0004](../../../docs/adr/0004-predefined-classes-stay-ascii.md)).
6. Generated code: a code point above 126 is emitted as a numeric literal (as today for non-printable characters), so it compares correctly with `int c`.
7. A lexer over `std::u32string` matches `\u{4E2D}`, `[\u{4E00}-\u{9FFF}]+` and `é` as single characters; a test covers it.
8. Regression check: the debug strings and generated lexers of the existing tests stay the same, except the complements of item 4, whose upper bound changes from 255 to 0x10FFFF; update those expected strings.

## UTS #18 (Unicode Regular Expressions)

Reference: [UTS #18](https://www.unicode.org/reports/tr18/), revision 25 (2025-01-16). Level 1 is RL1.1 to RL1.7, Level 2 is RL2.1 to RL2.7, Level 3 was retracted. A conformance claim must name the UTS #18 and Unicode versions (C0), and a partial one must list what is supported (C4). Optional features may sit behind a switch, off by default. This issue claims no conformance; the table maps each requirement to where it is handled.

| Requirement | Status |
|---|---|
| RL1.1 Hex notation | This issue (item 2). |
| RL1.2 Properties (`\p{..}`, `\P{..}`: General_Category, Script, Script_Extensions, Alphabetic, Uppercase, Lowercase, White_Space, Noncharacter_Code_Point, Default_Ignorable_Code_Point, Any, ASCII, Assigned; loose name matching per UAX #44) | [04](04-unicode-property-classes.md). |
| RL1.2a Compatibility properties (Annex C) | POSIX-compatible variant (ASCII), declared as such: [ADR 0004](../../../docs/adr/0004-predefined-classes-stay-ascii.md). |
| RL1.3 Subtraction and intersection (`[[a-z]--[aeiou]]`, `&&`) | [05](05-set-difference-and-intersection.md). |
| RL1.4 Simple word boundaries | Out of scope: a lexer has no word-boundary assertion (`\b` is backspace). |
| RL1.5 Simple loose matches (case-insensitive) | [06](06-case-insensitive-rules.md), low priority. |
| RL1.6 Line boundaries (CRLF, LF, CR, NEL, LS, PS; VT and FF optional) | [03](03-line-ends-option.md): reached through a reading option, as `crlfAsNewline` today; by default `.`, `^` and `$` know only `\n`. |
| RL1.7 Supplementary code points (match code points, not code units) | Generator side in this issue (item 1); input side in [02](02-decode-utf8-utf16-input.md). Until then a code unit is one character, and `std::u32string` is the type for full Unicode. |
| Level 2 (canonical equivalence, grapheme clusters, `\q{..}`, full case folding, `\N{name}`, full properties, properties of strings) | Out of scope. `\N{name}` (RL2.5) noted as an idea. |

## Out of scope (follow-up issues, in this order)

1. [02](02-decode-utf8-utf16-input.md) **Input decoding** (RL1.7): the generated lexer decodes UTF-8 (`std::string`) and UTF-16 (`std::wstring` on Windows, `std::u16string`) into code points, so a surrogate pair or a UTF-8 sequence is one character. Decide the handling of invalid sequences (UTS #18 gives no guidance). Like `\r\n`, a character then covers several positions of the input (see [ADR 0003](../../../docs/adr/0003-crlf-read-as-newline.md)).
2. [03](03-line-ends-option.md) **Line-end option** (RL1.6): replace the constructor argument `bool crlfAsNewline` by a mask `lineEnds` of the line ends read as `\n`: `CrLf | Cr | Nel | LsPs | VtFf`, with ready-made combinations (`LineEnds::Uts18` = all of them); default none (`\n` only). Examples: ECMAScript is `CrLf | Cr | LsPs`, C# adds `Nel`, Python, C and Rust are `CrLf | Cr`. Update ADR 0003 and the glossary (**Line end**: `\r` alone becomes a line end with `Cr`). Same trap as `crlfAsNewline`, to document with the same insistence: with a bit on, a rule naming that character (`\u{2028}`) never matches. Meaningful only on code points (`std::u32string`, or after [02](02-decode-utf8-utf16-input.md)).
3. [04](04-unicode-property-classes.md) **Unicode properties** (RL1.2): `\p{..}` / `\P{..}` generated from the Unicode Character Database as interval lists (`UnicodeData.txt`, `Scripts.txt`, `ScriptExtensions.txt`, `PropList.txt`, `DerivedCoreProperties.txt`, `PropertyAliases.txt`, `PropertyValueAliases.txt`). Fix and document the supported Unicode version. Include `ID_Start` / `ID_Continue` / `XID_*` (Level 2 properties, but what language specifications use for identifiers). `\P` is the complement over 0-0x10FFFF.
4. [05](05-set-difference-and-intersection.md) **Set operations** (RL1.3): difference `--` and intersection `&&` between bracketed classes. Check the conflict with `-` as a range or literal inside brackets today.
5. [06](06-case-insensitive-rules.md) **Case-insensitive rules** (RL1.5): simple case folding; declare which classes are closed under case.

Other ideas: a predefined `\R` (any line end of RL1.6); `\N{name}` (RL2.5); emitting large sets as a binary search or range table instead of a chain of comparisons.

## Notes

- With `std::wstring` on Windows, `wchar_t` is 16 bits: characters above U+FFFF arrive as two surrogate code units, and a rule on `\u{1F600}` will never match until [02](02-decode-utf8-utf16-input.md). Document that `std::u32string` is the type for full Unicode until then.
- For a `std::string` lexer, `Traits::to_int_type` gives 0-255: a rule on a code point above 255 never matches there. The generator does not warn (it does not know the instantiation type); document it.
- The alphabet bound is derived from the type today, in two places: `alphabetEnd = std::numeric_limits<CHARSET_TYPE>::max() + 1` in `LexerBuilder.cpp` (alphabet classes) and in `LexerTreeNode.cpp` (`MultiAntiInterval` as explicit intervals, used since [generator-errors 06](../../generator-errors/issues/06-negated-class-in-character-set-crashes.md), resolved, for a negated class inside brackets). With `char32_t` this is not 0x110000: `max()` is 0xFFFFFFFF and `+ 1` wraps to 0. Both must use `MAX_CHAR`.
- The `inverse` path of `toCpp` is wrong but dead code: with `inverse`, `Interval::toCpp` emits `c<=min||c>=max` (should be `c<min||c>max`), and `MultiInterval::toCpp` both wraps the list in `!(...)` and inverts each interval, joined by `||` (a double negation). The only call from outside the sets, `LexerBuilder.cpp:395`, passes `false`, and the recursive calls pass the same value along, so `inverse` is always `false` and the generated code is correct. Fixed separately in [generator-errors 07](../../generator-errors/issues/07-inverse-set-condition-is-wrong.md), which keeps the parameter.
- Performance: the set algebra and `BreakByPositionSet` work on intervals, so widening the range should not grow the DFA; check the build time of `testgen` (CppLexer) before and after.

## Comments

> *This was generated by AI during triage.*

Created on 2026-12-06 at the maintainer's request, after comparing NanoLexer with Lex for Unicode input.

Updated on 2026-12-18 with UTS #18 (revision 25), after a grilling session with the maintainer. The three open questions are settled:

- Escape syntax: both `\u{...}` and `\x{...}` (item 2).
- `\w`, `\d`, `\s` and the POSIX classes stay ASCII, the POSIX-compatible variant of RL1.2a, because the target is programming-language lexers ([ADR 0004](../../../docs/adr/0004-predefined-classes-stay-ascii.md)).
- `std::u32string` is enough for this issue; input decoding is the first follow-up ([02](02-decode-utf8-utf16-input.md)).

Also decided: no normalization; `.` stays "any but `\n`", and the other line ends of RL1.6 come from a reading option ([03](03-line-ends-option.md)) rather than from the generator; no warning for code points a `std::string` lexer cannot read; no backward compatibility required.

> *This was generated by AI during implementation.*

Resolved on 2026-12-18.

- `NanoLexer/LexerTreeNode.h`: `CHARSET_TYPE` is `char32_t`, with `MAX_CHAR` = 0x10FFFF; `char2stringExpr(CHARSET_TYPE)` emits a decimal number above 126. The two alphabet bounds (`alphabetEnd` in `LexerBuilder.cpp`, `MultiAntiInterval::toMultiInterval()`) use `MAX_CHAR`.
- `NanoLexer/NanoLexer.l`: `\u{...}` / `\x{...}` (1 to 6 hex digits, at most 10FFFF, else "Invalid code point escape (1 to 6 hex digits, at most 10FFFF)"); `\u` without a valid `{...}` is "Invalid code point escape (\u{...} expected)"; well-formed UTF-8 sequences (escaped or not, quoted or not) give one code point; any run of invalid bytes is one "Invalid UTF-8" error (overlong forms, surrogates and values above 10FFFF included). The grammar is unchanged: the scanner hands a `_CHAR_` over.
- Also fixed: the scanner rule `\\x|X` made every capital `X` a hex prefix (a rule `X` was a syntax error); `X` is now a letter. `testgen/cppLexer.cpp` used `ˆ` (U+02C6, copied from the standard) for the operators `^` and `^=`; it is now `^`.
- Tests: `tests/CodePointTestCase.cpp` (escapes and their bounds, `\xHH` unchanged, UTF-8 of 2 to 4 bytes, no normalization, surrogates as single code units, a CJK range, complements up to 10FFFF, `X`, the error messages), and the generated lexer `UnicodeLexer` (`testgen/unicodeLexer.cpp`) over `std::u32string` (`中` alone, a CJK run, `é`, U+1F600, `.` on U+00E8 and U+10000) and over `std::string` (the UTF-8 bytes of `é` are two characters). Updated: `MultiAntiIntervalTestCase` (bounds 255 become `MAX_CHAR`), `LexerFixture.Lexer02` (its rule held a lone byte 0x80, now invalid UTF-8: written `\x80`). The other debug strings and generated lexers are unchanged. 395 tests pass in Debug, 385 (plus 1 skipped) in Release. Generating all the test lexers takes 0.3 s.
- Docs: README (rows `.`, `\x3d`, `\u{...}`, `é`, ASCII classes; new section "Unicode" on escapes, UTF-8, normalization, surrogates, and what each string type can match), CLAUDE.md.
