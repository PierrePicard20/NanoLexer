# The generated lexer reads code units, not code points

Status: needs-triage
Category: enhancement
Related: [01](01-code-points-beyond-latin1.md) (must be done first)

## Problem

Once rules can name any code point ([01](01-code-points-beyond-latin1.md)), only a `std::u32string` lexer can match all of them: `_nl_get()` (`lexer_sk/cpp/Lexer.h`) returns one code unit per call (`Traits::to_int_type(_nl_c)`).

- In a `std::string` lexer, `é` arrives as the two bytes `C3 A9`, so a rule on `é` or `\u{E9}` never matches.
- In a `std::wstring` lexer on Windows (16-bit `wchar_t`) and in a `std::u16string` lexer, a character above U+FFFF arrives as two surrogates, so a rule on `\u{1F600}` never matches.

UTS #18 RL1.7 requires matching whole code points: matching by code unit is allowed only as a discouraged legacy mode, behind a switch.

## Expected behavior

1. The generated lexer decodes its input into code points: UTF-8 for 8-bit `CharT`, UTF-16 for 16-bit `CharT`, nothing for 32-bit `CharT`. `_nl_get()` returns one code point, which may cover several positions of the input, as `\r\n` does with `crlfAsNewline` ([ADR 0003](../../../docs/adr/0003-crlf-read-as-newline.md)). `_nl_unget()`, `less(n)`, `get()`, `unget()` and `_nl_atLineStart()` follow: `less(n)` counts positions and moves a cut inside a sequence before the sequence.
2. The match string and match length stay in positions (code units) of the input.
3. Invalid input (a truncated or overlong UTF-8 sequence, a lone surrogate in UTF-16, a value above 10FFFF) is decoded in a defined way. To decide (UTS #18 gives no guidance): one code unit becomes U+FFFD, or the code unit value itself is returned (so that `\u{D800}` can still match a lone surrogate, see item 2 of [01](01-code-points-beyond-latin1.md)), or a dedicated value that no rule matches.
4. How the user chooses decoding: by `CharT` alone (`char` means UTF-8), or by a constructor option, as `crlfAsNewline`, so that a `std::string` holding Latin-1 can still be read byte by byte. To decide; if there is a code-unit mode, it is not the default for UTF encodings (RL1.7).
5. Tests: a `std::string` (UTF-8) lexer and a `std::u16string` lexer match `é`, `中` and `\u{1F600}` as single characters, with correct match lengths in code units; invalid sequences give the behavior of item 3.

## Notes

- `char8_t` (`std::u8string`) is UTF-8 by definition; `char` is not. Decide whether they are treated alike.
- Performance: decoding adds a test per character for ASCII; check the build and run time of the CppLexer test.
- Once a character covers several positions, `crlfAsNewline` (or the mask of [03](03-line-ends-option.md)) composes with decoding: `\r\n` stays two positions, NEL (U+0085) in UTF-8 is two positions.
