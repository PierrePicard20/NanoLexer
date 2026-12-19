# The generated lexer can read `\r\n` as a single `\n`

`.` is any character but `\n`, so it matches the `\r` of a Windows line end, and an end-of-line anchor `$` that knew `\r\n` would disagree with it. We handle `\r\n` where the generated lexer reads its characters: when an option of the constructor (the field `crlfAsNewline` of its `Options`, off by default) is set, `\r\n` is read as one `\n`, so `.`, `[^\n]`, `\n`, `^` and `$` all agree. The automaton does not depend on the option: the code using the lexer chooses for each lexer object, without generating the lexer again.

## Considered Options

- **Only `$` knows `\r\n`**: `.+` on `abc\r\n` gives `abc\r` where `.+$` gives `abc`, and the end of `r` becomes ambiguous for a rule that accepts `\r`.
- **`.` also excludes `\r`**: changes the existing lexers, leaves `[^\n]` matching `\r`, and cannot be switched after generation without generating two automata.
- **An option of the generator, or a `nanolex` directive**: frozen in the generated code, while the line ends depend on the input.
- **Nothing**: every description handles `\r` by hand, and `$` does not match before `\r\n`.

## Consequences

- The input is not modified: the match string keeps its `\r`, and the match length counts it. A character read by the rules may therefore cover two positions of the input, so code giving characters back must not assume one position per character. Input decoding ([ADR 0005](0005-input-decoded-by-code-unit-size.md)) relies on the same rule, with characters of up to 4 positions.
- With the option on, a rule that requires `\r` before `\n` never matches a line end. This is why it is off by default.
- A `\r` alone is never a line end.
- Reading a character costs about one more comparison.
