# The generated lexer decodes its input by the size of its code unit; invalid input becomes surrogates

Rules name code points, so the generated lexer decodes its input into code points where it reads its characters: UTF-8 when `CharT` is 1 byte (`char` and `char8_t` alike), UTF-16 when it is 2 bytes, nothing when it is 4 bytes (`char32_t`, and `wchar_t` outside Windows). A constructor option (`codeUnits`, off by default) reads one code unit per character instead, for a `std::string` holding Latin-1 or for UCS-2. Input that is not valid UTF-8 or UTF-16 is still read, as values that valid input never produces: a lone UTF-16 surrogate is its own value (D800-DFFF, so that a rule on `\u{D800}` matches it, as in an undecoded `std::wstring`), and each byte that does not belong to a valid UTF-8 sequence is one character U+DC00 + byte (U+DC80-U+DCFF, the "surrogateescape" of Python's PEP 383). Nothing is lost, U+FFFD in the text stays distinct from an error, and a description can turn invalid bytes into a lexeme with `[\u{DC80}-\u{DCFF}]+`.

## Considered Options

- **U+FFFD per maximal subpart** (the practice Unicode recommends for conversion): loses the bytes, and an error cannot be told from a U+FFFD in the text.
- **The byte value itself** (Latin-1 fallback): a lone byte 0xE9 would match a rule on `é`.
- **A dedicated value above 10FFFF**: the generated code tests complements as `!(...)`, so `.` and every negated class would match it.
- **A generator option or a `nanolex` directive choosing the encoding**: frozen in the generated code, while the encoding depends on the input (as for line ends, [ADR 0003](0003-crlf-read-as-newline.md)).
- **No code-unit mode**: a `std::string` in Latin-1 could not be read. UTS #18 RL1.7 allows code-unit matching only as a non-default legacy mode, which `codeUnits` is.

## Consequences

- A character may cover up to 4 positions; the match string and match length stay in positions.
- Stepping back cannot just skip UTF-8 continuation bytes: in `C3 80 80` the last byte is an escaped byte of its own. A whole sequence is stepped back only when the bytes before the current position form a valid sequence ending exactly there.
- A 4-byte `CharT` is not checked: a value above 10FFFF or a surrogate is read as is, and matches `.` and the complements but no positive set.
- A BOM is an ordinary character (U+FEFF): the lexer does not skip it.
