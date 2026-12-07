# Support the anchors `^` and `$` and the trailing context `r/s`, as in Lex

Status: needs-triage
Category: enhancement

## Problem

NanoLexer has no equivalent of three Lex operators:

| Lex | Meaning in Lex | NanoLexer today |
|---|---|---|
| `^r` | `r`, only at the beginning of a line | `^` outside brackets is a syntax error (it is a token only for `[^...]`) |
| `r$` | `r`, only at the end of a line | `$` is an ordinary character (`tests/LexerTestCase.cpp`, `Lexer02` and `Lexer03`, rely on it) |
| `r/s` | `r`, only when followed by `s`; `s` is not part of the lexeme and is read again by the next match | `/` is an ordinary character |

Without them, line-oriented syntaxes (preprocessor directives, comments starting a line, header lines) and constructs that need lookahead (`1..2` lexed as `1` `..` `2`, not `1.` `.2`; a keyword only when followed by `(`) need contexts or actions that inspect the text by hand.

## Expected behavior

### Syntax

- `^` is an anchor only as the first character of a rule; `$` only as its last character; `/` at most once in a rule, outside quotes, brackets and parentheses. They apply to the whole rule: `^a|b` is `^(a|b)`, `a|b$` is `(a|b)$`, `a|b/c|d` is `(a|b)/(c|d)` (lowest precedence, as in Flex; see the precedence of `|` in [generator-errors 08](../../generator-errors/issues/08-alternation-binds-tighter-than-concatenation.md)).
- `^`, `$` and `/` are ordinary characters when escaped (`\^`, `\$`, `\/`), quoted (`"/"`), inside brackets (except `^` first in brackets, as today) and in a verbatim expression (`addVerbatimExpression`).
- `^` elsewhere than at the start of a rule, `/` inside parentheses, two `/` in a rule, `$` together with `/` in the same rule, an empty `r` or `s` (`/x`, `x/`), and any of the three in a macro are syntax errors, reported like the other ones (`syntax error at row N in expression '...'`).
- Unlike `^` and `/`, a `$` that is not the last character of a rule stays an ordinary character, as in Flex.

### `^`: beginning of line

- A rule `^r` matches only when the match starts at the beginning of the input or right after a `\n`.
- It works in every context. In a pushed context, "the match starts" means the match of the rule within the context, so `^` sees the lines of a multi-line comment.
- Implementation hint, as in Flex: when a context has at least one `^` rule, its DFA has two initial states, one built from all its rules (at the beginning of a line) and one from the rules without `^`. The generated code chooses one when it enters state 0, including when it comes back to state 0 (`state0` / `state0_noread`) in a sub-context. To know the previous character at the very start, the lexer keeps the beginning of the input. A context without `^` rule generates exactly the same code as today.

### `$`: end of line

- A rule `r$` matches `r` only when it is followed by `\n`, by `\r\n`, or by the end of the input. The line end is not part of the lexeme.
- This differs from Flex, where `r$` is exactly `r/\n`: with `\n` only, a rule such as `[^\r\n]+$` never matches a Windows line, and at the end of a file without a final newline nothing matches.
- At the end of the input, the generated code must accept `r$` in the state where `r` is complete. Today a state goes to a common `eof:` label when `get()` returns `Traits::eof()`. The end of input becomes, for these states, a transition of its own.

### `r/s`: trailing context

- The whole text `r s` takes part in the longest match and in the rule priority, as in Lex: the length compared between rules is the length of `r s`.
- The lexeme is the `r` part only. The `s` part is given back to the input (`nbRead` goes back by its length) before the rule's action, push or pop runs, so `getMatchString()` and `getMatchLength()` in the action see `r` only, and the next match starts at `s`.
- Supported when `r` or `s` has a fixed length, computed from the tree: a character, a class or a set count 1; a sequence, the sum of its parts; an alternation, the common length of its branches if they have the same; `{n}` on a fixed-length part, n times its length; `*`, `+`, `?` and `{n,m}` with n≠m are not fixed. When both are variable, `generateLexer()` reports an error naming the rule (`variable trailing context: r or s must have a fixed length`). Flex accepts that case with a warning and may give a wrong split. NanoLexer refuses it.
- Works in every context. In a sub-context, the given-back `s` is read again from state 0 of the context. On a pop rule, it is given back before returning to the pushing rule, so the main-context lexeme ends before `s`.
- The accepted lexeme saved for a rollback (`accept()` and the copy of the lexer state) carries the length of `r`, not of `r s`.

### Debug strings and generated code

- The DFA debug string shows what the tests need to check: the second initial state of a context with `^` rules, the end-of-input transitions of `$` rules, and the length given back by a trailing-context accept (for example `accept 1 back 2`). The exact notation is free, but it is documented in `LexerFixture` tests.
- A lexer whose rules use none of the three operators generates the same code and the same debug string as today.

## Compatibility

Making `/` an operator changes the meaning of existing rules that use it unescaped. All of these must be rewritten as `\/` or quoted:

- `testgen/cMultilineCommentLexer.cpp:22`, `testgen/cppLexer.cpp:39`, `testgen/stateLexers.cpp:21` and `:22`: `/\*` and `/`;
- `tests/nl/NlComments.nl:13`: `/\*`;
- `tests/DescriptionReaderTestCase.cpp:264`, `:497`, `:506`: `/\*`.

With `$` an anchor at the end of a rule, `tests/LexerTestCase.cpp` `Lexer02` and `Lexer03` (`[0-9]+$`) must become `[0-9]+\$` to keep their meaning and expected strings.

Rules added with `addVerbatimExpression` (C++ and arithmetic operators `/`, `/=`) and quoted ones (`"/*"`) are not affected. A user rule with an unescaped `/` or a final `$` changes meaning or becomes a syntax error. Mention it in the README, with the regular expression syntax.

## Tests

- DFA-structure tests (`LexerFixture`): the debug strings of `^a`, `a$`, `a/b`, `a+/b`, `a/b+`, of a context mixing `^` and plain rules, and the syntax errors listed above. Add the "variable trailing context" error to `ErrorMngtTestCase`.
- Generated-lexer tests (a `testgen/` or `tests/nl/` lexer), checked with `checkLexemes`:
  - `^#[a-z]+` beside `[a-z#]+`: `#if` at the beginning of a line, after a `\n`, and in the middle of a line;
  - `[a-z]+$` beside `[a-z]+`: before `\n`, before `\r\n`, at the end of the input, in the middle of a line;
  - `[0-9]+/\.\.` beside `[0-9]+\.[0-9]*` and `\.\.`: `1..2` gives `1`, `..`, `2`, and `1.5` gives `1.5`;
  - `if/\(` beside an identifier rule: `if(` gives `if` then `(`; `ifx` gives an identifier;
  - a trailing-context rule and a `^` rule in a pushed context (comment), including the effect on the lexeme of the pushing rule.
- `nanolex`: a `.nl` description using the three operators reads to the same debug string as the hand-built generator (`DescriptionReaderTestCase`).

## Notes

- The three parts are independent and can be implemented in the order `/`, `$` (which reuses the giving back of `s` for the line end), then `^`. Split this ticket if needed.
- Interaction with [dfa-minimization 01](../../dfa-minimization/issues/01-minimal-dfa.md): states with the same accepted lexeme but a different length given back, or a different end-of-input behavior, must not be merged.
- Interaction with [unicode 01](../../unicode/issues/01-code-points-beyond-latin1.md): if the end of input becomes a transition, the value chosen for it must stay outside the character range.

## Comments

> *This was generated by AI during triage.*

Created on 2026-12-06 at the maintainer's request, after the comparison with Lex. The list of rules affected by the compatibility change comes from a grep over `testgen/`, `tests/` and `example/`.

**Open questions for the maintainer:**

- `$`: also before `\r\n` and at the end of the input (recommended above), or strictly `/\n` as in Flex?
- Trailing context with both parts variable: an error (recommended above), or a warning with a documented split (the longest `r`), as Flex does?
- Breaking change on `/`: accept it, or keep `/` literal when its left side is empty (so `/\*` keeps working), at the cost of a rule that is harder to explain?
