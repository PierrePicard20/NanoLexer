# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Overview

NanoLexer is a C++20 library that generates small, human-readable C++ lexers from regular expressions. Users write a small "generator" program against `NanoLexer::LexerGenerator` (`include/NanoLexer.h`), which emits a header-only lexer template class (e.g. `ArithmeticLexer.h`). The generated header has no dependency on the library.

Primary target is MSVC on Windows; GCC/Clang support is not finished (sources use backslash includes like `<gtest\gtest.h>` and Windows-specific paths).

## Build & test

Requires CMake, Flex and Bison (gnuwin32 packages work on Windows). GoogleTest only when `PACKAGE_TESTS=ON`; with `USE_VCPKG=ON` and `VCPKG_ROOT` set, the vcpkg toolchain is used to find it.

```bash
# library only
cmake -B build -DCMAKE_INSTALL_PREFIX=/path/to/install
cmake --build build --config release
cmake --install build

# with tests
cmake -B build -DUSE_VCPKG=ON -DPACKAGE_TESTS=ON
cmake --build build
ctest --test-dir build                      # add -C Debug/Release for multi-config generators

# single test / suite: run the gtest binary directly
<path-to>/tests.exe --gtest_filter=CppLexerTest.TestBacktrack
<path-to>/tests.exe --gtest_filter=LexerFixture.*
```

All tests are compiled into one executable `tests` (registered with CTest as a single test). New test files must be added to `SRCS` in `tests/CMakeLists.txt`.

The build dir must be `<repo>/build` (or any dir exactly one level below the repo root): `NanoLexer.y` includes `../../NanoLexer/LexerTreeNode.h` relative to the generated parser in `<build>/NanoLexer/`.

The `example/` directory is a standalone consumer project (`find_package(NanoLexer)`), built separately against an installed NanoLexer with `-DCMAKE_PREFIX_PATH=...`.

## Architecture

**Pipeline** (all inside the static library `NanoLexer/`):

1. `NanoLexer.cpp` — implements the public `LexerGenerator` API: collects macros, expressions and contexts, drives parsing and DFA construction, then fills `$(...)` substitution variables and writes output files.
2. `NanoLexer.l` / `NanoLexer.y` — Flex/Bison grammar for the regex syntax itself. Bison/Flex run at build time and produce `NanoLexerParser.cpp`, `NanoLexerLexer.cpp`, `tokens.h` in the build dir (never edit those; edit the `.l`/`.y`). The Bison parser is pure: all its state is in the `ParseContext` (`shared.h`) that `parseString()` receives — the generator's arena, the `MacroLookup` over the generator's macros (used only during the parse), the error messages and their suffix, the macro name handed over by the scanner — and the Bison stack holds raw node and set pointers. The Flex scanner stays global (flex 2.5.4 has no reentrant mode) and is reset at each parse. Each rule (`LexerGenerator::Expression`) and each macro keeps its parsed tree; no tree is kept in global data.
3. `LexerTreeNode.{h,cpp}` (namespace `RegularExpression`) — regex syntax tree (`ConcatNode`, `OrNode`, `StarNode`, `LeafNode`, `RangeNode`, `ExceptNode`, `EndNode`, ...) and character-set algebra (`Set`, `Interval`, `MultiInterval`, `MultiAntiInterval`, `EmptySet`, `WholeSet`). Characters are Unicode code points (`CHARSET_TYPE` is `char32_t`): every complement goes up to `MAX_CHAR` (0x10FFFF), never to the type's maximum; the scanner reads an expression as UTF-8 (one code point per sequence, invalid UTF-8 is an error) and the escapes `\u{...}` / `\x{...}`, `\xHH` and octal (`\0` to `\377`, the longest run of 1 to 3 octal digits; `\8` and `\9` are the digits). Uses the followpos/position-set construction (`PositionSet`) to go directly from regex to DFA. Nodes and sets live in the `Arena` (a `std::pmr::monotonic_buffer_resource`) owned by each `LexerGenerator`, as raw pointers, and are never destroyed one by one: every member of a node or set must allocate from the arena, and set operations and `clone()` take the destination arena; the predefined classes and `EmptySet`/`WholeSet` are function-local `static const` objects (see [ADR 0001](docs/adr/0001-syntax-tree-in-monotonic-arena.md)). `ArenaLeakTestCase` checks, in Debug with the MSVC debug heap, that a destroyed generator leaves no heap block.
   `UnicodeProperties.{h,cpp}` — `findUnicodeProperty()`: the set of a Unicode property class `\p{...}`, or an error message; the scanner calls it and hands the set to the parser (`_PROPERTY_`). Its tables, `UnicodeData.cpp` (interface `UnicodeData.h`), are generated from the Unicode Character Database by `tools/generateUnicodeData.py <version>` and committed: never edit them. Groupings (`L`, `LC`), `Any`, `ASCII` and `Assigned` are computed, not stored.
   Case-insensitive group `(?i:r)`: the parser counts the open groups (`ParseContext::caseInsensitiveDepth`, never the scanner, which may be one token ahead) and `writtenSet()` adds the case equivalents (`CaseFolding.{h,cpp}`, table `caseEquivalents` of `UnicodeData.cpp`) to each character and interval as it is reduced, before any union, complement or set operation: it cannot be done on the finished tree, where a class is one set. So each macro is parsed twice and keeps a second tree, `caseInsensitiveTree`, for its uses in a group. ASCII and non-ASCII characters are never equivalent (see [ADR 0007](docs/adr/0007-case-insensitivity-separates-ascii.md)).
   Inside brackets, the scanner counts the depth of nested classes and the grammar (`class_content`) computes the set operations `--` and `&&` at once, as explicit intervals (`Set::combine()`): the tree only holds the resulting set. Operands are classes only and a right operand is never a union; dedicated error rules, ending with `YYABORT`, say how to rewrite what is refused. The `nanolex` reader counts the depth too (`patternEnd()`).
4. `LexerBuilder.{h,cpp}` — `State` / `LexerContext`: `ComputeLexer()` builds the DFA of each context over alphabet classes (the intervals on which every leaf set is constant), minimizes it (Moore's partition refinement, first partition by accepted lexeme id) and rebuilds one transition per target, numbering the states breadth-first from `s0`; then it emits the C++ state-machine code (switch + `goto _nl_stateN`; every internal name of the generated lexer starts with `_nl_`, see [ADR 0002](docs/adr/0002-internal-names-prefixed-nl.md)) plus the debug string used by tests. A transition on single characters is a `case` of a `switch`, on another set an `if` whose condition is `Set::toCpp()`, except on a *large set* (more intervals than `largeSetThreshold`, a `MultiInterval` or the excluded intervals of a `MultiAntiInterval`): `LargeSets`, shared by the contexts of a lexer during `generateLexer()`, numbers each distinct interval list, the transition tests `_nl_inSet(_nl_setN, _nl_c)` (negated for a complement), and the tables plus the binary search go to `$(LargeSets)`, empty without a large set (see [ADR 0006](docs/adr/0006-large-sets-as-interval-tables.md)).

**`nanolex` frontend** (`nanolex/`): `DescriptionReader` (static library `nanolex_reader`) is a hand-written, line-oriented reader turning a Lex-like description file (`.nl`) into a configured `LexerGenerator` or a list of errors formatted `file.nl(line): message`; `main.cpp` is the `nanolex` CLI (`nanolex file.nl -o <dir> [-l cpp] [-Werror]`). Spec: `.scratch/nanolex-frontend/spec.md`.

**Contexts**: a lexer can have several contexts (`newContext`, `setPushContext`, `setPopAction`). Non-main contexts become separate methods in the generated class (needed for things like C multiline comments and strings).

**Reading characters**: the generated code reads with `_nl_get()` and steps back with `_nl_unget()` only, never by changing `_nl_nbRead`: a character may cover several positions. `_nl_get()` decodes UTF-8 for a 1-byte `CharT` and UTF-16 for a 2-byte `CharT` (not a 4-byte one), unless the constructor option `codeUnits` is set; a lone surrogate is its own value and each byte outside a valid UTF-8 sequence is U+DC00 + byte (see [ADR 0005](docs/adr/0005-input-decoded-by-code-unit-size.md)). The constructor option `lineEnds` (a mask of type `LineEnds`, member of the generated class: bits `CrLf`, `Cr`, `Nel`, `LsPs`, `VtFf`, combinations `Ascii`, `EcmaScript`, `CSharp`, `Uts18`) chooses line ends that `_nl_get()` returns as `\n`, the value tested being the character as read; with `CrLf`, `\r\n` is one character covering two positions, and `_nl_atLineStart()` decodes the character before the match (see [ADR 0003](docs/adr/0003-crlf-read-as-newline.md)). The constructor takes `Options { lineEnds, codeUnits }`. `_nl_get()` returns -1 at the end of the input: the public constant `eof`, which the generated code tests through the internal `_nl_eofValue` (a `%state` member may hide `eof`; never `Traits::eof()`, which is U+FFFF for a 16-bit `CharT`). The one exception is `less(n)` (skeleton, called by main-context actions only, checked by `_nl_inOnMatch`): it sets `_nl_nbRead` to a count of positions, moving a cut inside a character (`_nl_characterStart()`, or before the `\r` of `\r\n`) to its start. Main-context actions read past their match with the public `get()` / `unget()` (same scope as `less()`), thin wrappers that assert `_nl_inOnMatch` and call `_nl_get()` / `_nl_unget()`; `lex()` asserts that an action did not leave the lexeme empty.

**Declared lexemes**: `declareLexeme()` / `%lexeme` add `Lexeme` elements without rule, after those of the main-context rules (no state, absent from `getDebugString()`). A main-context action reports one with the public `accept(l)` (same scope as `less()`), a thin wrapper of `_nl_accept()`.

**Hidden rules**: a rule that matches some text but that no state of its context's automaton accepts (`LexerContext::findHiddenRules()`, on the automaton of `determinize()` before minimization, accept at the end of the input and both initial states included) leaves the list of rules before the keywords are chosen, with a warning (`getWarnings()`) naming the rules accepted in its place. The minimal automaton is the same without it, so it is built again only if keywords are folded. Its lexeme, its action and the ids of the other rules stay. nanolex prints these warnings after `generateLexer()`, at the line given by `Description::ruleLines` (keyed by context and rule name), then checks `-Werror`, before `generateFiles()`.

**Keyword tables** (`setKeywordsTable()`, `%keywords_table`, off by default): `KeywordTables.{h,cpp}` choose, on the positions of the main context's tree, the rules matching a single printable-ASCII text, or all its case variants (`(?i:if)`), that a later rule (the host rule) also matches; `generateLexer()` removes them from the automaton and emits a `std::unordered_map` of the exact keywords of every host rule, and another of the case-insensitive ones (hash and equality ignoring ASCII case), looked up second, each only if it has keywords. They are looked up by `_nl_findKeyword()` in `lex()` once the match is final, before the action, only when the accepted rule is a host rule (the match of an `r$` rule at the end of the input, or of `r/s` once `s` is given back, may have a keyword's text). Skeleton placeholders `$(KeywordIncludes)`, `$(KeywordTables)`, `$(KeywordLookup)` sit at the end of existing lines, so that the header is unchanged without tables. `LeafNode::getWritten()` keeps the character written in a case-insensitive group, from which `writtenText()` gives the text and the characters matched at each place. A case-insensitive keyword is folded only if wholly so, if its variants share one host rule and if no earlier rule left in the automaton matches one of them (else the shared tables would steal that rule's match); `rulesMatching()` walks sets of positions, never the 2^n variants. A keyword that could have a host but is not folded is reported by `getInfos()` (information messages, not warnings: `-Werror` ignores them), which nanolex prints at the rule's line (`Description::ruleLines`).

**Trailing context** (`r/s`): the automaton matches `r s`, then the generated code gives `s` back (`GiveBack` in `LexerBuilder.h`): `back N` characters when `s` has a fixed length, else `keep N` characters of the match (`N` the length of `r`), which needs `_nl_matchStart` in a pushed context. It is emitted only for the rules that need it. The main context gives back in `_nl_saved` (restored by the rollback), a pushing or pushed-context rule in the current state, before its action.

**Rollback in a pushed context**: a state accepting no rule that a match may reach after a complete one (`EmissionContext::afterMatch`) fails with `goto _nl_rollback`; the accepting states leading to such a state (`State::isRemembered()`) store their number and position in the locals `_nl_lastMatch` and `_nl_lastEnd`, reset at `_nl_state0` (so it is start code: no `_nl_state0_noread` in these contexts). `_nl_rollback` restores the position and jumps to `_nl_stateN_matched`, where the action, push or pop of the state is written; the end of the input jumps there too. There `_nl_c` is eof: nothing to `_nl_unget()`. An action is never written a second time for a rollback or the end of the input, as it may declare a label. Emitted only in the contexts that need it. A failed push is final in a pushed context (exponential time otherwise).

**Rollback in the main context**: to an accept, by `lex()`, which restores `_nl_saved`. To a match of a pushing rule, which is not an accept, by the mechanism of the pushed contexts (`_nl_lastMatch`, `_nl_rollback`, `_nl_stateN_matched`), where only the matches of pushing rules are remembered (`EmissionContext::canRollbackTo()`): it restores the position, then runs the push (the *late push*). Every plain accept there resets `_nl_lastMatch`: the last complete match wins. A failed late push is an ordinary failed push (last accept, else failure): no other pushing rule is tried. Without a match to go back to, `_nl_rollback` goes to `_nl_eof`, as an initial state may come there at the end of the input with nothing read. Emitted only in the main contexts where a match may fail after one of a pushing rule; there, a pushing rule matched at the end of the input also runs its push.

**End of line** (`r$`): `s` is a `LineEndNode`, a `\n` given back as any trailing context (`back 1`). The end of the input is not a character and is in no set: a state whose positions contain a `LineEndNode` also accepts the rule there (`State::getIdLexAtEnd()`, `eof->` in the debug string), with nothing to give back (`_nl_unget()` must not follow `eof`).

**Beginning of line** (`^r`): a context with such rules has two initial states, `s0` (all the rules) and one without the `^` rules (`^->s0;else->s1;` or `else->fail;` in the debug string, where `->start` is the next match of a pushed context). `_nl_atLineStart()` chooses at `_nl_state0`, when a match starts; a transition back to `s0` inside a match goes to `_nl_state0_continue`. This choice is emitted only in the contexts that need it. An initial state accepts nothing: if its positions accept a rule (`a*`), the state reached later with the same positions is another one.

**Skeleton templates**: `lexer_sk/<language>/` (only `cpp/Lexer.h` today) contains template files with placeholders such as `$(LexerName)`, `$(LexemeNames)`, `$(LexerContextsMethods)`, `$(OnCreate)`, `$(PublicMembers)`. `generateFiles(language, outputPath)` looks up `lexer_sk/` **next to the running executable** and writes `<LexerName><skeleton filename>` to a path **relative to the executable's directory**. That's why every executable target that generates lexers has a POST_BUILD step copying `lexer_sk/` beside it; the installed package exposes `NanoLexer_LEXER_SK_DIR` for consumers.

## Tests

Two kinds of tests in `tests/`:

- **DFA-structure tests** (`LexerTestCase.cpp`, `CharSetExprTestCase.cpp`, via `LexerFixture`): build a `LexerGenerator` in-process and compare `getDebugString()` to an expected textual dump of states (`s0:'a'->s1;...else->accept N;`). Expression ids are 1-based in order of addition. Set-algebra tests (`IntervalTestCase`, `MultiIntervalTestCase`, `MultiAntiIntervalTestCase`) include `NanoLexer/LexerTreeNode.h` directly and create their sets with a local `RegularExpression::Arena`; `setHelpers.h` builds multi sets (`multiOf`, `antiOf`) and tests membership whatever the class (`isMember`). `SetAlgebraTestCase` checks every operation of every pair of classes against a reference computed character by character.
- **Generated-lexer tests** (`CppLexerTestCase`, `ArithmeticLexerTestCase`, `CommentLexerTestCase`, `SimpleLexer1TestCase`): include headers generated by `testgen/`. The `testgen` executable defines the lexers (one `gen*Lexer()` per file in `testgen/`) and takes the output directory as its only argument. `tests/CMakeLists.txt` runs it through an `add_custom_command(OUTPUT ...)` that writes to `<build>/tests/generated/` and reruns only when `testgen` or `lexer_sk/cpp/*` change. Adding a new generated lexer means adding its header to `GEN_HEADERS` there. To change a generated lexer, edit its `testgen/*.cpp` definition, not the generated header. Lexers described by `.nl` files in `tests/nl/` are generated the same way by `nanolex` (list them in `NL_LEXERS`; the file base name must be the lexer name). Reader tests (`DescriptionReaderTestCase`) compare the `getDebugString()` of a read description with a hand-built `LexerGenerator`. Use `checkLexemes<Lexer, Lexeme>(text, expected)` from `checkLexemes.h` to assert token sequences, and `expressionError(expression)` from `expressionError.h` to get the first error message of a rule. `InputDecodingTestCase` checks the reading of the generated lexers (`get()` forward, `unget()` backward, through `tests/nl/NlDecode.nl`) against a reference UTF-8 decoder (Unicode Standard, Table 3-7) over every sequence of 1-2 bytes and of 3-4 boundary bytes, and a reference UTF-16 decoder.

## Agent skills

### Issue tracker

Issues and specs are local markdown files under `.scratch/<feature>/`. See `docs/agents/issue-tracker.md`.

### Triage labels

Default five roles (`needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`), recorded as a `Status:` line in each issue file. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: `GLOSSARY.md` + `docs/adr/` at the repo root. See `docs/agents/domain.md`.
