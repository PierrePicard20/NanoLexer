# Case-insensitive matching never relates ASCII to non-ASCII

In a group `(?i:r)`, two characters are equivalent when they have the same simple case folding (`CaseFolding.txt` of the Unicode Character Database, status C and S), **except that an ASCII and a non-ASCII character are never equivalent**. The exception removes two characters only: U+017F LATIN SMALL LETTER LONG S, which folds to `s`, and U+212A KELVIN SIGN, which folds to `k`. NanoLexer is meant for lexers of programming languages, whose case-insensitive keywords (SQL, Pascal, Visual Basic) are ASCII: `(?i:select)` must not accept `ſelect`, just as `\d` does not accept `٣` ([ADR 0004](0004-predefined-classes-stay-ascii.md)). Letters out of ASCII are still equivalent to each other: `(?i:é)` matches `É`. Perl has the same mode, `/aai`.

## Considered Options

- **Plain simple case folding (UTS #18 RL1.5)**: the usual meaning of `(?i:...)` in tools for Unicode text, but each keyword with an `s` or a `k` would accept texts its language rejects.
- **ASCII-only folding**: no table needed, and the same result for ASCII keywords, but `(?i:é)` would silently not match `É`.
- **Full case folding** (`ß` equivalent to `SS`): one character for several, so a match would change length; not a matter of character sets any more.

## Consequences

- RL1.5 of UTS #18 is not claimed; the [user documentation](../USER_DOCUMENTATION.md) says why.
- An ASCII keyword has ASCII variants only, so lowercasing a match in ASCII is enough to look it up in a keyword table.
- The equivalences are generated with the other Unicode tables (`tools/generateUnicodeData.py`), which apply the exception.
- The closure is applied to each character and interval when it is parsed, before the unions, complements and set operations of its class: `(?i:[^a])` is `[^aA]`. The predefined classes and `\p{...}` are not closed. A macro therefore keeps two trees, one for its uses in a group.
