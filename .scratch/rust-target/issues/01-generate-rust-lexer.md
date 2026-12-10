# Generate a lexer in Rust

Status: needs-triage
Category: enhancement

## Problem

NanoLexer only generates C++. `generateFiles(language, outputPath)` takes a language, and `nanolex` has a `-l <language>` option, but the language only selects the skeleton directory `lexer_sk/<language>/`. Everything substituted into the skeleton is C++ code built by the generator:

- the state machine of each context, emitted by `LexerBuilder.cpp` (`State::toCpp`, `LexerContext::bodyToCpp`, `declareToCpp`): a `switch` per state and `goto stateN` / `goto state0` / `goto fail` / `goto eof` between labels, conditions `c>=min&&c<=max`, `Traits::eof()`;
- the fragments built in `LexerGenerator::generateLexer()` (`NanoLexer.cpp`): the `case` of `$(LexCases)` (`return getAcceptedLexeme();`, `break;`), `$(UnknownRecovery)` (`current = saved; current.nbRead = 1;`), the lexeme names and expressions cases;
- the character literals (`char2stringExpr` in `LexerTreeNode.cpp`).

So `lexer_sk/rust/` alone cannot produce a Rust lexer. A Rust user today has to call a C++ lexer through FFI or write the lexer by hand.

## Expected behavior

`generateFiles("rust", outputPath)` (and `nanolex file.nl -l rust`) writes one Rust module `<lexer_name>_lexer.rs` (naming to decide) that behaves like the C++ lexer generated from the same description: same lexemes, same longest match and rule priority, same contexts with push and pop, same eof and unknown handling (`SkipAttempt` / `SkipOneChar`), same rollback to the last accept.

### Code emission per language

- The generator keeps one DFA per context (unchanged: `ComputeLexer()`, minimization, `getDebugString()`); only the emission depends on the language. Introduce a code emitter per target language (C++ and Rust), chosen from the `language` given to `generateFiles()`, instead of the C++ strings built in `generateLexer()` and `LexerBuilder`.
- Consequence: the code substituted into the skeleton must be built in `generateFiles()` (or the emission of every language must be kept until then), not once in `generateLexer()` as today.
- An unknown language is an error (`NanoLexerException`), as a missing `lexer_sk/<language>` is today.

### Generated Rust

- Rust has no `goto`. Each context is a function whose states are an integer (or an `enum`) driven by a `loop { match state { ... } }`, the `goto stateN` becoming `state = N; continue;`. Labeled blocks may be used where they are simpler. The code must stay human readable, as the C++ one.
- Input: the lexer borrows its input (`&'a str` or `&'a [u8]`, to decide) and `get_match_string()` returns a slice of it, as the C++ `string_view`. The lexer reads code units (bytes) as the C++ lexer reads `char`s, so the character sets keep their 0-255 meaning (see [unicode 01](../../unicode/issues/01-code-points-beyond-latin1.md) for code points).
- `Lexeme` is a Rust `enum` with `Unknown` and `Eof`, plus the names of the rules (naming convention to decide: `if_` / `If`).
- The `State` of the skeleton becomes a struct implementing `Clone` (the lexer keeps `current` and `saved`), the actions run as its methods (`&mut self`).
- `lex()` returns the lexeme, or the return type set by `setReturnType()`; an action returns a value with `return Some(...)`, as `std::optional` in C++.

### User code

- The actions, the members, the prologue, `onCreate`, `onStartLex`, the eof, unknown and context-failure actions are copied verbatim: in a Rust lexer they are Rust code. A description is written for one target language; nothing translates the code.
- Each placeholder must have a Rust equivalent or be refused. `addPublicMembers` / `addProtectedMembers` / `addPrivateMembers` have no direct meaning in Rust (to decide: fields and `impl` items with `pub` / without, or an error for `protected`).
- `getMatchString()`, `getMatchLength()`, `getAcceptedLexeme()`, `lexemeFound()`, `get()` exist under Rust names (`get_match_string()`, ...), documented in the skeleton.

### `nanolex`

- `-l rust` generates the Rust lexer. The `.nl` format is unchanged; the code blocks of the description are in the target language.

## Tests

- DFA-structure tests are unchanged (the DFA does not depend on the language).
- Generated Rust lexers: some `testgen/` or `tests/nl/` descriptions with Rust actions (arithmetic, comments with a pushed context, unknown text in both recovery modes, a typed `lex()`), compiled and run by `cargo test` (or `rustc --test`) from CTest, when a Rust toolchain is found (the test is skipped otherwise).
- Same token sequences as the C++ lexers on the same inputs.

## Open questions

- Input type: `&str` (UTF-8, slices always valid strings only if the rules never split a character) or `&[u8]`.
- Generic over the input like the C++ template, or one concrete type.
- Output: one `.rs` file, or a crate. File naming (`snake_case`).
- Replacement for the public/protected/private members.
- How to cut the work: emitter abstraction with the C++ output unchanged first (refactoring checked by the existing tests), then the Rust emitter and skeleton.

## Comments

> *This was generated by AI during triage.*

Created on 2026-12-10 at the maintainer's request: "add an option: generate a lexer in the Rust language".
