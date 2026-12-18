# Let main-context actions read ahead with `get()` and give back with `unget()`

Status: ready-for-agent
Category: enhancement

## Problem

Some lexemes cannot be described by a regular expression, or only by one the lexer author should not have to write:

- **C++ raw string literal** `R"delim( ... )delim"`: the closing sequence depends on the opening one. `R"x(a)y")x"` is one lexeme; its text contains `)y"`, which closes a raw string with the delimiter `y`, not this one.
- **JavaScript regular expression literal**: `/` is a division in `a / b` and starts a regex in `= /b[/]\/c/`. Which one it is depends on the previous lexeme, a fact the lexer author keeps in the lexer state, not in the rules.

Today an action can only read the text its rule matched. The only way to read further is to call the internal `_nl_get()` and `_nl_unget()`, which `nanolex` warns about (ADR 0002) and which are not documented.

## Expected behavior

Two new members of the lexer state (`_nl_State` of the C++ skeleton), part of the Lexer API, without the `_nl_` prefix (ADR 0002), like `less()`:

- `int get()`: reads the next character, which becomes part of the lexeme (`getMatchString()` and `getMatchLength()` include it), or returns `Traits::eof()` at the end of the input, without moving. With `crlfAsNewline`, `\r\n` is one character `\n` covering two positions (ADR 0003).
- `void unget()`: gives back the last character read, a whole `\r\n` with `crlfAsNewline`. Counts characters, where `less(n)` counts positions.

Both are thin public members: `assert(_nl_lexer->_nl_inOnMatch)` (the flag added for `less()`), then a call to `_nl_get()` / `_nl_unget()`. The generated reading code keeps calling `_nl_get()` / `_nl_unget()` directly: it runs outside the actions, and its code does not change.

### Where the calls are allowed

Same scope as `less()`:

- the actions of the main-context rules, pushing rules included (their action runs after the pushed context has returned), the default action and the unknown action;
- not the eof action, not the actions of a pushed context (the generated code may already have read the character after the match there: a `get()` would desynchronize the scan, e.g. a `get()` in the action of `[0-9]+` in a pushed context swallows the `>` that pops it), not from outside the lexer. The flag assert checks it in Debug.

### Rules

- `unget()` asserts `_nl_nbRead > 0` before stepping back: never before the beginning of the lexeme.
- `unget()` after a `get()` that returned `Traits::eof()` is a misuse, documented but not detected: `get()` did not move, so `unget()` gives back a real character.
- A lexeme left empty by the action (by `unget()`, or `less(0)`) makes `lex()` loop forever, matching the same text with the same rule. `lex()` asserts, after `_nl_onMatch()`, that the lexeme is not empty unless it is the end of the input. `less()` keeps its own assert.
- The effects of the actions are not undone by `unget()`, as for `less()`.
- `get` and `unget` are members of the lexer state: in an action or in `%state` code, they hide `std::get` for an unqualified use (`get<0>(t)` no longer compiles: write `std::get<0>(t)`), and a `%state` member named `get` or `unget` is a compilation error. A context may still be named `get` (its method is `_nl_ctx_get`).

### Documentation

- Skeleton: a comment on each function, as for `less()`.
- README: a section next to "Giving the end of a lexeme back: `less`", with the raw string example, the scope, the eof misuse, the empty lexeme, and the `std::get` hiding.

## Tests

Generated-lexer tests (`tests/nl/`), with `%type` (a lexeme name with no rule is [declared-lexemes 01](../../declared-lexemes/issues/01-declare-lexeme-and-accept.md)):

Raw string, written with the rule `R\"[a-z]*\(` whose action reads up to `)delim"` with `get()` and gives everything back with `unget()` (or `less()`) when it is missing:

| Input | Lexemes |
|---|---|
| `a R"x(a)y")x" b` | `a`, `R"x(a)y")x"`, `b` |
| `R"()"b` | `R"()"`, `b` |
| `R"x(ab cd` (unterminated) | `R"x(` (reported as unterminated by the action), `ab`, `cd` |
| `R"x(a\r\nb)x" c` with `crlfAsNewline` | `R"x(a\r\nb)x"`, `c` |
| `R"x(a\r\nb` with `crlfAsNewline` | `R"x(`, `a`, `b` |

JavaScript regex, with the rule `\/` whose action reads a regex when the state allows one (`[...]` classes and `\` escapes included, stopping at a line end) and gives everything back otherwise:

| Input | Lexemes |
|---|---|
| `a / b / c` | `a`, `/` (division), `b`, `/` (division), `c` |
| `a = /b[/]\/c/ ; d` | `a`, `=`, `/b[/]\/c/` (regex), `;`, `d` |
| `a = /b` + line end + `c` | `a`, `=`, `/` (division: no closing `/`), `b`, `c` |

Both were prototyped on 2026-12-17 with `_nl_get()` / `_nl_unget()`, then with `less()` in place of the `unget()` loop: same lexemes. Also:

- `get()` and `unget()` in the action of a pushing rule and in the unknown action (both recoveries).
- Death tests in Debug: `get()` in a pushed-context action, `unget()` at the beginning of the lexeme, an action leaving the lexeme empty with `unget()`.
- `NlInternalNames.nl`: its `%state` member `get` is renamed (it now collides with the API); the context `get` stays.

## Notes

- Changing the context from an action (push and pop in action code) was considered and rejected: see [.out-of-scope/context-change-in-actions.md](../../../.out-of-scope/context-change-in-actions.md). `get()`, `unget()` and `less()` cover the conditional cases it was meant for, without changing the generated state machine.
- Reading ahead is allowed only in the main context: a raw string inside a pushed context cannot be lexed this way.

## Comments

> *This was generated by AI during a grilling session.*

Decided by the maintainer on 2026-12-17/18: keep both `get()` and `unget()` (not `get()` plus `less()` only); public members asserting `_nl_inOnMatch` rather than renaming `_nl_get()`; the same scope as `less()`; the three `unget()` guards above.

## Agent Brief

**Category:** enhancement
**Summary:** Add `get()` and `unget()` to the generated lexer state, so that a main-context action can read past its match and give characters back.

**Current behavior:**
An action sees only the text its rule matched. Reading further needs the internal `_nl_get()` / `_nl_unget()`, warned about by `nanolex` and undocumented.

**Desired behavior:**
See "Expected behavior" above, which is part of this brief.

**Key interfaces:**
- `_nl_State` (C++ skeleton): public `int get()` and `void unget()`, each asserting `_nl_lexer->_nl_inOnMatch` and forwarding to `_nl_get()` / `_nl_unget()`.
- `lex()` (skeleton): after `_nl_onMatch()`, assert the lexeme is not empty unless it is the end of the input.
- The library and `nanolex` are unchanged: the generated code differs only by the skeleton.

**Acceptance criteria:**
- [x] The raw string and JavaScript regex inputs above give the lexemes listed, with and without `crlfAsNewline` where listed
- [x] `get()` / `unget()` work in the action of a pushing rule and in the unknown action, with both unknown recoveries
- [x] In Debug, asserts fire on `get()` from a pushed-context action, on `unget()` at the beginning of the lexeme, and on an action leaving the lexeme empty
- [x] A lexer that does not call them has the same generated code as before, apart from the skeleton
- [x] The README documents both functions: scope, `\r\n`, the eof misuse, the empty lexeme, the `std::get` hiding
- [x] The full test suite passes in Debug and Release

**Out of scope:**
- Reading ahead from a pushed-context action
- Detecting `unget()` after a `get()` that returned `Traits::eof()`
- Returning a lexeme name that no rule has (declared-lexemes 01)
