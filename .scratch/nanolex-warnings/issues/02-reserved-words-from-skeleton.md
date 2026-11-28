# Declare the reserved words in the skeleton instead of hard-coding them in nanolex

Status: needs-triage
Category: enhancement
Related: [01](01-nowarn-and-warnings-as-errors.md), [subcontext-actions 02](../../subcontext-actions/issues/02-deferred-action-match-snapshot.md)

## Problem

nanolex warns when description code uses a name the generated lexer uses itself (reserved words). The list is hard-coded in `nanolex/DescriptionReader.cpp` (`reservedWords`, plus `current`/`saved` for the user code section), but each word is defined elsewhere:

| Reserved word | Defined in |
|---|---|
| `lexer`, `nbRead`, `get`, `lexemeFound` | `lexer_sk/cpp/Lexer.h`, members of `struct State` |
| `onCreate`, `onStartLex`, `onMatch` | `lexer_sk/cpp/Lexer.h`, methods of `struct State` |
| `current`, `saved` | `lexer_sk/cpp/Lexer.h`, private members of the lexer |
| `main_context` | `NanoLexer/NanoLexer.cpp` (`mainContextName`), called by the skeleton |

The list is copied a third time in `tests/DescriptionReaderTestCase.cpp` (`ReservedWordInActionWarnsAtRuleLine`). Renaming or adding a `State` member in the skeleton without updating nanolex silently disables or misses the warning, and no test notices, since the test copies the same list. The list is also C++-specific while nanolex accepts `-l <language>`: another skeleton would have other reserved words.

The context names stay computed from the description, as today.

## Desired behavior (draft, to be decided at triage)

### The skeleton declares its reserved words

Marker lines in `lexer_sk/cpp/Lexer.h`, right above `struct State`, so that whoever edits `State` sees them:

```cpp
//$reserved: lexer nbRead get lexemeFound onCreate onStartLex onMatch main_context
//$reserved-usercode: current saved
```

- `//$reserved:` words are reserved in every checked text (actions, `%state` blocks, user code section).
- `//$reserved-usercode:` words are reserved in the user code section only.
- `generateFiles()` drops the marker lines: they never appear in a generated header.

### The library exposes them

- New function in the public API (`include/NanoLexer.h`), e.g. `std::optional<ReservedWords> NanoLexer::getReservedWords(const std::string& language)` returning `{ everywhere, userCodeOnly }`, read from the skeleton of `language` found the same way as `generateFiles()` (`lexer_sk/<language>/` next to the running executable).
- The library still emits no warning (decision of subcontext-actions 02): it only provides the list.

### nanolex uses them

- `readDescription()` takes the language (or the reserved words) as a parameter; the CLI passes the `-l` value (default `cpp`).
- The hard-coded list in `DescriptionReader.cpp` disappears; the context names are added to the skeleton's list as today.
- Unknown language or skeleton without marker lines: no reserved-word check (or a located error? see open questions).

### Consistency test

A test reads `lexer_sk/cpp/Lexer.h` and checks both directions:

- **No stale word**: every word of the marker lines occurs as a whole identifier in the skeleton outside the marker lines (catches a rename that forgot the markers).
- **No missing word**: every member declared directly in `struct State` (variables and methods, excluding the `$(StateMembers)`, `$(OnCreate)`, ... placeholders and the relays `getMatchString`, `getMatchLength`, `getAcceptedLexeme`) and the `State` members of the lexer are in the marker lines (catches an addition that forgot them). A simple line-based regex is enough for this skeleton; it is not a C++ parser.
- `ReservedWordInActionWarnsAtRuleLine` loops over the list returned by the library instead of its own copy.

## Open questions

- **API shape.** A free function `getReservedWords(language)` or a `LexerGenerator` method? Return type: a small struct with two lists, or a list of `{ word, usercodeOnly }`?
- **Marker syntax.** `//$reserved:` lines, or a `$(...)`-style placeholder consistent with the other skeleton variables? The marker must be stripped from the generated header in either case.
- **`main_context`.** Its name comes from `mainContextName` in the library, not from the skeleton. List it in the marker line (one source for nanolex, but two places to rename), or have the library add it to the list itself (`mainContextName` stays the single source)?
- **Missing skeleton or markers.** When the skeleton of the `-l` language is missing, the CLI fails later in `generateFiles()` anyway. Should `readDescription()` report a located error early, or skip the reserved-word check silently?
- **Reader tests without a skeleton.** `DescriptionReaderTestCase` runs in `tests.exe`, which has `lexer_sk/` beside it (POST_BUILD copy). Read the real skeleton in those tests, or let them pass a hand-built list to `readDescription()` so that they stay independent of the skeleton (the consistency test covering the skeleton side)?

## Acceptance criteria (draft)

- [ ] The reserved words are declared once, in `lexer_sk/cpp/Lexer.h`; no generated header contains the marker lines.
- [ ] `DescriptionReader.cpp` and `DescriptionReaderTestCase.cpp` contain no hard-coded reserved-word list.
- [ ] nanolex warns on exactly the same words as before (all existing reserved-word tests pass unchanged in their expectations).
- [ ] Renaming a `State` member in the skeleton without updating the markers makes the consistency test fail; adding a `State` member without listing it makes it fail too (checked by hand once, described in the test comment).
- [ ] The behavior for a missing skeleton or missing markers matches the decision taken above, with a test.
- [ ] The full test suite passes.
