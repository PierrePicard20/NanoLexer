# The generated lexer can read chosen line ends as a single `\n`

`.` is any character but `\n`, so it matches the `\r` of a Windows line end, and an end-of-line anchor `$` that knew `\r\n` would disagree with it. Other languages have still other line ends (ECMAScript adds LS and PS, C# adds NEL, UTS #18 RL1.6 adds VT and FF). We handle line ends where the generated lexer reads its characters: an option of the constructor, the mask `lineEnds` of its `Options` (type `LineEnds`, a member of the generated class; `LineEnds::None` by default), chooses the line ends read as one `\n`, so `.`, `[^\n]`, `\n`, `^` and `$` all agree. The automaton does not depend on the option: the code using the lexer chooses for each lexer object, without generating the lexer again.

The mask has five independent bits: `CrLf` (`\r\n`), `Cr` (a `\r` not followed by `\n`), `Nel` (U+0085), `LsPs` (U+2028, U+2029) and `VtFf` (U+000B, U+000C). Ready-made combinations: `Ascii` (`CrLf | Cr`: Python, C, Rust), `EcmaScript` (`Ascii | LsPs`), `CSharp` (`EcmaScript | Nel`) and `Uts18` (all the bits). The mask applies to the value of the character as the lexer reads it, decoded or not: with the option `codeUnits` on a 1-byte `CharT`, the byte 0x85 is NEL.

## Considered Options

- **Only `$` knows `\r\n`**: `.+` on `abc\r\n` gives `abc\r` where `.+$` gives `abc`, and the end of `r` becomes ambiguous for a rule that accepts `\r`.
- **`.` also excludes `\r`**: changes the existing lexers, leaves `[^\n]` matching `\r`, and cannot be switched after generation without generating two automata.
- **An option of the generator, or a `nanolex` directive**: frozen in the generated code, while the line ends depend on the input.
- **Nothing**: every description handles `\r` by hand, and `$` does not match before `\r\n`.
- **A single boolean for `\r\n`** (the first version of this decision): leaves `//.*` swallowing a U+2028 in ECMAScript, with no way to make `^` and `$` agree with a hand-written class.
- **`Cr` implying `CrLf`**: removes the odd combination `Cr` without `CrLf` (where `\r\n` is an ordinary `\r` followed by `\n`), at the cost of bits that are no longer independent. The ready-made combinations keep the user away from it.
- **`Nel` ignored for a 1-byte `CharT` read as code units**: would protect Windows-1252 text, where 0x85 is `…`, at the cost of a second rule; the byte is NEL in Latin-1, which the option `codeUnits` reads.

## Consequences

- The input is not modified: the match string keeps the original characters, and the match length counts their positions. A character read by the rules may therefore cover several positions of the input, so code giving characters back must not assume one position per character. Input decoding ([ADR 0005](0005-input-decoded-by-code-unit-size.md)) relies on the same rule, with characters of up to 4 positions.
- With a bit on, a rule that names that character (`\r\n`, `\r`, `\u{2028}`, `\f`, ...) never matches it. This is why the default is `None`.
- With the bit `Nel` and the option `codeUnits` on a `std::string` holding Windows-1252, the character `…` (0x85) is a line end.
- Reading a character costs a few more comparisons.
