# Recognize keywords by a table lookup on their host rule's match

Status: resolved
Category: enhancement
Related: [unicode 03](../../unicode/issues/03-line-ends-option.md), [unicode 04](../../unicode/issues/04-unicode-property-classes.md), [unicode 06](../../unicode/issues/06-case-insensitive-rules.md) (none blocks this ticket)

## Problem

A language's keywords are written as one rule each (`if`, `while`, ...) before an identifier rule. Each keyword adds states to the main-context automaton, and each state adds a `switch` and its `goto`s to the generated code. Measured on `CppLexer` (testgen), with the same rules described in `.nl` files:

| | with the 73 keyword rules | without them (identifier only) |
|---|---|---|
| main-context states | 372 | 26 |
| header lines | 3976 | 847 |
| header size | 183 KB | 38 KB |

A table of 73 entries costs about 80 lines. The same result can be had by hand today (`%lexeme` for each keyword, one identifier rule whose action looks the match up and calls `accept()`), but the user must write and maintain the table and loses the keyword rules of the description.

## Expected behavior

See the glossary: **Keyword**, **Host rule**.

### Switch

- `nanolex`: a line `%keywords_table` (no argument) in the definitions section.
- Library: `LexerGenerator::setKeywordsTable(bool)`.
- Off by default. Off, nothing changes: same automaton, same generated code, same `getDebugString()`.

### Which rules are folded

On, a main-context rule `k` that matches exactly one text `w` (whatever its spelling: `if`, `"if"`, `i(f)`, `char16_t`) is folded into a host rule, i.e. removed from the automaton and recognized by a table lookup, when all of these hold:

1. `k` has no push, no trailing context, no anchor (`^`, `$`). It may have an action.
2. Every character of `w` is printable ASCII (0x20-0x7E). The table compares positions, not decoded characters: an ASCII value is never part of a UTF-8 sequence nor of a UTF-16 surrogate pair, and a printable one is a line end for no option, so a match has the positions of `w` exactly when it has its characters, whatever `CharT`, `codeUnits` and the line-end option. A non-ASCII character depends on `CharT` and `codeUnits`; a control character may be read as a line end (`\n` also matches `\r\n` with `crlfAsNewline`; `\r`, `\v`, `\f` become line ends with the mask of [unicode 03](../../unicode/issues/03-line-ends-option.md)).
3. No rule of higher priority than `k` matches `w` (otherwise `k` never wins and is left alone).
4. The first rule after `k`, in priority order, that matches `w` exists, belongs to the main context and has no push, no trailing context and no anchor. It is the host rule of `k`: the rule that would win on `w` if `k` did not exist.

Rules of pushed contexts are never folded and never hosts. A lexer may have several host rules, each with its own keywords.

### Finding the rules that match `w`

No extra automaton is built. On the main context's syntax tree (all rules, each ending with its `EndNode`), with the `firstpos`/`followpos` already computed for the DFA construction:

1. `P = firstpos(root)`;
2. for each character `c` of `w`: `P` = union of `followpos(p)` for the leaves `p` of `P` whose set contains `c`;
3. the `EndNode`s of the final `P` are the rules that match exactly `w`.

This handles anchors and trailing context with no special case:

- `r$` ends with a `LineEndNode`: it never matches `w` alone and is not in the list. Correct: it always wins by a longer match (the line end, or the end of the input where the accept at end wins), with or without folding.
- `r/s` is matched as `r s`: `i/f` matches `if` and, before the host, prevents the folding (without `k`, it would win on `if`). `if/x` matches `ifx`, a longer match that wins either way: it is not in the list.
- `^r` rules are in the root (`s0`): `^i[a-z]` before the host is in the list and prevents the folding (it would win at the start of a line).

Keywords cannot intercept one another (each matches only its own text), so all decisions are taken in one pass, then the DFA is built without the folded keywords.

### Generated lexer

- One table per host rule (implemented as a single table for all the host rules, see Comments): a `static const std::unordered_map<std::basic_string_view<CharT>, Lexeme>`, built once, with an internal name (prefix `_nl_`, [ADR 0002](../../../docs/adr/0002-internal-names-prefixed-nl.md)). `<unordered_map>` and `<string_view>` are included only when a table exists.
- The lookup is done once, on the final match (after a rollback, if any), before any action. When the match of a host is found in its table, the accepted lexeme is the keyword's, and the action run is the keyword's own action, or the default action if it has none: `getAcceptedLexeme()`, `less()`, `get()`/`unget()` and `accept()` behave in it exactly as when the keyword's rule is matched by its own states. The host's action runs only when the match is not in the table.
- The `Lexeme` enum, the lexeme names and ids are unchanged.

### Debug string

With the switch on, `getDebugString()` lists each table after the states of the main context, for example `keywords(5):if->1,while->2;` (host id, then each keyword text and its id, in id order). The folded keywords have no state.

### Information message

(Changed from a warning, see Comments.) `nanolex` prints an information message (`file.nl(line): info: ...`, not subject to `-Werror`) when a rule matching exactly one text is not folded although a lower-priority rule matches its text, with the reason: own push, trailing context or anchor; character outside printable ASCII; intercepting rule (named) before the host; host with push, trailing context or anchor. No warning when no lower-priority rule matches the text (an operator) nor when a higher-priority rule does (case 3).

### Documentation

- README: `%keywords_table` with the other definitions, `setKeywordsTable()` with the library API, the folding conditions, and that the result is the same lexer, only smaller.
- `.scratch/nanolex-frontend/spec.md`: the `%keywords_table` directive in the mapping table.

## Tests

Every exception decided above must have its own test: a DFA-structure test (debug string showing which keywords are folded and which keep their states) and, where the behavior at run time could differ, a generated-lexer test (`tests/nl/`) comparing the lexer with the table to the same description without it (`checkLexemes`).

Folded:

- [x] Plain case: `if`, `while`, `[a-z]+`: both folded into `[a-z]+`; `i`, `ifx`, `whil`, `if` followed by an operator give the same lexemes as without the table.
- [x] Keyword spelled as `"if"` and as `i(f)`; keyword with digits and `_` (`char16_t`).
- [x] Keyword with its own action: the action runs (with `less()`, `get()`/`unget()`, `accept()` in it), the host's action does not; a keyword without action runs the default action.
- [x] Several host rules, each with its own table.
- [x] Rollback: `if`, `[a-z]+`, `[a-z]+\.\.\.` on `if..`: the lexer reads `if..`, rolls back to `if`, and reports `if_`.
- [x] `r$` rule transparent: `if`, `[a-z]+$`, `[a-z]+`: `if` is folded into `[a-z]+`; `if` at the end of the input and before `\n` give the lexemes of the lexer without the table (the `$` rule wins in both).
- [x] Trailing rule with a longer match transparent: `if`, `if/x`, `[a-z]+`: `if` is folded; `ifx` and `if` give the same lexemes as without the table.
- [x] `CharT` other than `char` (`char16_t`, `wchar_t`), with and without `codeUnits` and `crlfAsNewline`: same lexemes as without the table.

Not folded (keeps its states; warning in `nanolex` unless stated otherwise):

- [x] Keyword with a push (`if %push Ctx`).
- [x] Keyword with a trailing context (`if/\(`).
- [x] Keyword with an anchor: `^if`, `if$`.
- [x] Keyword with a non-ASCII character (`été`); keyword containing a control character: `\n`, `\r`, `\t`.
- [x] Intercepting rule between the keyword and the host: trailing (`i/f`), anchored (`^i[a-z]`); the warning names it. (A plain one, `i[a-z]`, is the host itself by condition 4: the keyword is folded into its table.)
- [x] Host with a push, host with a trailing context, host with `^`.
- [x] Rule of higher priority than the keyword matching its text (including the same keyword twice): no warning.
- [x] Rule matched by no lower-priority rule (an operator): no warning.
- [x] Single-text rule of a pushed context: not folded, no warning.

Switch:

- [x] Off by default: `getDebugString()` and the generated header identical to the current ones (existing tests unchanged).
- [x] Reader test: `%keywords_table` gives the same `getDebugString()` as a hand-built generator calling `setKeywordsTable(true)`.
- [x] `CppKwLexer`: `CppLexer` of testgen generated again with the table, checked against `CppLexer` with `checkLexemes` on texts including keyword prefixes and extensions (`i`, `ifx`, `char16_t1`, `static_cast_`) and keywords next to operators; its main context has 26 states.

## Comments

> *This was generated by AI during a grilling session.*

Decided by the maintainer on 2026-12-20: the generator detects keywords itself (no explicit keyword list) but only when the switch is on, off by default; a keyword may have its own action; case-insensitive keywords are out of scope (`[bB][eE]...` is not a single text); no `%nowarn` (out of scope, see `.out-of-scope/nowarn-directive.md`). No ADR: with a switch off by default, the choice is cheap to reverse. No Unicode prerequisite: restricting folded keywords to printable ASCII makes the folding independent of the line-end mask of unicode 03; the `\p{...}` host test belongs to unicode 04, the folding of case-insensitive keywords to a follow-up of unicode 06.

Implemented on 2026-12-20. The test list said a plain intercepting rule (`if`, `i[a-z]`, `[a-z]+`) prevents the folding; by condition 4 it is the host rule (it is the rule that would win on `if` without the keyword), so `if` is folded into its table: `KeywordsTableTest.HostIsTheFirstRuleMatchingTheText`. A rule with a trailing context matching a single text that a later rule matches (`if/x` with `[a-z]+`) gets the warning too. There is a single table for all the host rules, not one per host: the text of a keyword ends a match of its own host rule only (no rule before the keyword matches it, the host is the first one after), so `_nl_findKeyword()` only checks that the accepted rule is one of the hosts (the match of `r$` at the end of the input, or of `r/s` once `s` is given back, may have a keyword's text), then looks the match up. The table is a `std::unordered_map<std::basic_string<CharT, Traits>, Lexeme, _nl_KeywordHash, std::equal_to<>>` (transparent FNV-1a hash) rather than a map of `basic_string_view`: it owns its keys, built from ASCII literals for any `CharT`, and is looked up with the match string without a copy; it includes `<functional>` and `<unordered_map>`. An intercepting rule is the host itself: its warning reads "the rule 'X', which would match its text without it, has ...". The warnings reach nanolex through the new `LexerGenerator::getWarnings()` and `Description::ruleLines`. Tests: `tests/KeywordsTableTestCase.cpp` (DFA, reader, generated lexers `KwMix`, `KwActions`, `CppKw` from `testgen/keywordLexers.cpp` and `testgen/cppLexer.cpp`), CLI warnings in `tests/NanolexTestCase.cpp`.

Changed by the maintainer on 2026-12-20: a rule left in the automaton is reported as an information message (`info:`), not a warning, so that `-Werror` does not turn it into an error. API: `LexerGenerator::Info` and `getInfos()` (were `Warning` and `getWarnings()`). The test lists above still say "warning": read "information message".
