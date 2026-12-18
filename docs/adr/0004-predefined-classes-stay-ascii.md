# The predefined classes stay ASCII

NanoLexer is meant for lexers of programming languages, where a digit is `0`-`9` and an identifier letter is whatever the language says, never "any Unicode letter" by default. So `\d`, `\w`, `\s`, `\D`, `\W`, `\S` and the POSIX classes (`[:alpha:]`, `[:digit:]`, ...) keep their ASCII definitions even though rules can name any code point: this is the "POSIX-compatible" variant that UTS #18 (Unicode Regular Expressions, RL1.2a) allows, instead of its recommended Unicode definitions (`\d` = `\p{gc=Decimal_Number}`, `\w` = alphabetic, marks, digits, connector punctuation and join controls). A rule that wants Unicode classes names them with Unicode properties (`\p{Nd}`, `\p{Alphabetic}`, ...), as the language specification usually does (for example ECMAScript identifiers are defined with `ID_Start` and `ID_Continue`).

## Considered Options

- **Unicode definitions (UTS #18 Standard variant)**: `\d` would accept `٣` (U+0663) and a number rule written `\d+` would accept text the language rejects; every description would have to write `[0-9]` to be correct, and the short forms would only serve the wrong cases.
- **A generator option choosing the variant**: two meanings for the same pattern, depending on a setting far from the rule.

## Consequences

- A description reads the same whatever the input type: `\d` is `[0-9]` in a `std::string` and in a `std::u32string` lexer.
- The complements (`\D`, `\W`, `\S`) are taken over all code points (0-0x10FFFF), so they do match non-ASCII characters.
- A conformance statement for UTS #18 must declare the POSIX-compatible variant of RL1.2a.
