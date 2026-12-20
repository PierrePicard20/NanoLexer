# Quoted strings and verbatim expressions are not literal text

Status: needs-triage
Category: bug
Related: [unicode 04](../../unicode/issues/04-unicode-property-classes.md) (waits for this ticket: the meaning of `\p{...}` between quotes follows from it)

## Problem

A rule can write literal text between double quotes (`"/*"`, `"a*"`), and `addVerbatimExpression(expr)` is documented as "no special character will be interpreted". Neither is literal text today.

How quotes are handled:

- In the regex scanner, an unescaped `"` produces no token: it toggles a global `verbatim` flag. In verbatim mode only the special characters (`. ( ) [ ] - + * { } \ ? ^ | , /`) become ordinary characters, and a final `$` is no longer an anchor. Every other scanner rule applies as outside quotes.
- `addVerbatimExpression(expr)` wraps `expr` in quotes without escaping anything, and calls `addExpression`.
- The `nanolex` description reader passes the pattern unchanged to `addExpression`. It tracks quotes only to find where the pattern ends (the first blank not quoted, escaped or inside brackets), and a `"` toggles its quoted state even inside brackets.

Observed with `nanolex` (one rule per description, generated code inspected, 2026-12-20):

| Pattern | Result | Expected |
|---|---|---|
| `"a*"` | `a` then `*` | same (correct) |
| `\"`, `[\"]` | the character `"` | same (correct) |
| `"a\"b"` | `a"b` | same (correct) |
| `"\d"` | the class `[0-9]` | the text `\d`, or an error |
| `x"{L}"` | the macro `L` is expanded ("Unknown macro identifier 'L'" when it does not exist) | `x{L}` as text |
| `"abc` (no closing quote) | `abc`, no error | an error |
| `["]`, `[a"b]` | syntax error | a class containing `"` (as in Lex) |
| `"\"` | the character `"` | follows from the escapes kept between quotes |

Through the library API:

- `addVerbatimExpression("\\d")` matches a digit, not the text `\d`.
- `addVerbatimExpression("{L}")` expands the macro `L`.
- `addVerbatimExpression("a\"b")` becomes `"a"b"`: `a`, then `b` outside quotes, then an unterminated quote.
- `addVerbatimExpression("\\")` becomes `"\"`: it matches `"`, not `\`.

## Expected behavior (to confirm in triage)

1. Between quotes, only character escapes are interpreted (`\n`, `\t`, `\"`, `\\`, `\u{...}`, ...: what Lex and flex keep in a string). Class escapes (`\d`, `\w`, `\s` and their complements), macro references `{name}` and, once they exist, property classes `\p{...}` are not: decide whether each is literal text or an error.
2. A quote left open at the end of the expression is a parse error.
3. Inside brackets, `"` is an ordinary character, both in the regex scanner and in the end-of-pattern search of the description reader.
4. `addVerbatimExpression(expr)` matches exactly the text `expr`, whatever it contains (`\`, `"`, `{`, `$`, ...): it escapes its argument instead of only wrapping it in quotes.
5. Tests: DFA-structure tests for each row of the table above and each API case; a `nanolex` description with `["]` followed by an action.

## Notes

- Possible break: a rule relying on `"\d"` or `"{macro}"` between quotes changes meaning or becomes an error; one relying on an unterminated quote becomes an error. Search the test lexers, `testgen` and `example/` for such uses, and mention the change in the README.
- The README section on the regex syntax should state exactly what is interpreted between quotes.
