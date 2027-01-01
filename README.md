# NanoLexer

NanoLexer generates lexers in C++ from regular expressions. The generated lexer is a single header without any dependency, small, efficient and as readable as possible. It is meant primarily for programming languages, but not only.

A lexer is described either in a Lex-like file, given to the command-line tool `nanolex`, or with a C++ API.

**[Read the user documentation](docs/USER_DOCUMENTATION.md)**, or start from the [complete examples](example).

## Requirements

- A C++20 compiler. MSVC 2026 on Windows is the one tested; GCC and Clang are not supported yet.
- CMake 4.3.1 or later
- Flex and Bison; on Windows, the GnuWin32 packages [flex](https://gnuwin32.sourceforge.net/packages/flex.htm) and [bison](https://gnuwin32.sourceforge.net/packages/bison.htm) are suitable
- GoogleTest, only to build the tests

The generated lexers only need a C++20 compiler.

## Installation

Run these commands from the root of the repository. The build directory must be directly under it, as `build` here:

```bash
cmake -B build -DCMAKE_INSTALL_PREFIX=/path/to/install
cmake --build build --config Release
cmake --install build --config Release
```

This installs the tool `nanolex` in `bin`, the library, and a CMake package found by `find_package(NanoLexer)` (see [CMake integration](docs/USER_DOCUMENTATION.md#10-cmake-integration)).

To build and run the tests:

```bash
cmake -B build -DPACKAGE_TESTS=ON -DUSE_VCPKG=ON
cmake --build build --config Release
ctest --test-dir build -C Release
```

With `USE_VCPKG=ON`, GoogleTest is the one installed with vcpkg, whose directory is given by the environment variable `VCPKG_ROOT`.

## Features

**Describing a lexer**

- [Description files](docs/USER_DOCUMENTATION.md#2-the-description-file) with the three sections of Lex, and the command-line tool [`nanolex`](docs/USER_DOCUMENTATION.md#command-line-and-messages)
- [C++ API](docs/USER_DOCUMENTATION.md#9-the-c-api) with the same features
- [Macros](docs/USER_DOCUMENTATION.md#2-the-description-file): named expressions reused by the rules
- [Longest match, then first rule](docs/USER_DOCUMENTATION.md#which-rule-wins)
- [Errors located](docs/USER_DOCUMENTATION.md#command-line-and-messages) by file and line, warnings, and `-Werror`
- [Detection of the rules that are never accepted](docs/USER_DOCUMENTATION.md#hidden-rules)

**Regular expressions**

- [Usual operators](docs/USER_DOCUMENTATION.md#patterns): alternation, groups, `*`, `+`, `?`, `{n}`, `{n,}`, `{n,m}`, `.`, classes and negated classes
- [Quoted text](docs/USER_DOCUMENTATION.md#special-characters), and verbatim expressions in the API
- [Escapes](docs/USER_DOCUMENTATION.md#patterns): ANSI C, octal, hexadecimal, code points
- [Predefined classes](docs/USER_DOCUMENTATION.md#patterns): `\d`, `\w`, `\s`, their complements, and the POSIX classes
- [Nested classes, difference `--` and intersection `&&`](docs/USER_DOCUMENTATION.md#set-operations)
- [Case-insensitive groups](docs/USER_DOCUMENTATION.md#ignoring-case) `(?i:r)`
- [Trailing context](docs/USER_DOCUMENTATION.md#looking-at-what-follows-rs) `r/s`
- [Anchors](docs/USER_DOCUMENTATION.md#beginning-and-end-of-line-r-and-r) `^r` and `r$`

**Unicode**

- [Expressions over code points](docs/USER_DOCUMENTATION.md#unicode), written in UTF-8
- [Unicode properties](docs/USER_DOCUMENTATION.md#unicode-properties) `\p{...}` and `\P{...}`: general category, script, script extensions, binary properties (Unicode 18.0.0)
- [Input decoded](docs/USER_DOCUMENTATION.md#unicode) from UTF-8, UTF-16 or UTF-32 according to the string type, or [read without decoding](docs/USER_DOCUMENTATION.md#constructors-and-options)
- [Invalid input](docs/USER_DOCUMENTATION.md#invalid-input) read without loss, and recognizable by a rule

**Contexts**

- [Contexts](docs/USER_DOCUMENTATION.md#5-contexts-comments-strings-nesting) pushed and popped by the rules, for comments and strings
- [Nested constructs](docs/USER_DOCUMENTATION.md#nested-constructs)
- [Return to the last complete match](docs/USER_DOCUMENTATION.md#going-back-to-a-shorter-match) when a longer one fails

**Actions**

- [C++ actions](docs/USER_DOCUMENTATION.md#4-actions) on the rules, and a default action
- [Ignored lexemes](docs/USER_DOCUMENTATION.md#4-actions)
- [Choice of the type returned by the lexer](docs/USER_DOCUMENTATION.md#returning-your-own-tokens)
- Actions for the [end of the input](docs/USER_DOCUMENTATION.md#returning-your-own-tokens) and for [unknown text](docs/USER_DOCUMENTATION.md#unknown-text), with two ways to go on after it
- [Lexer state](docs/USER_DOCUMENTATION.md#keeping-data-between-lexemes): user data, restored when the lexer goes back
- [`less`, `get` and `unget`](docs/USER_DOCUMENTATION.md#6-adjusting-a-lexeme-from-an-action): shorten or extend a lexeme
- [Declared lexemes and `accept`](docs/USER_DOCUMENTATION.md#reporting-another-lexeme-accept): report another lexeme than the one of the rule
- [User code](docs/USER_DOCUMENTATION.md#2-the-description-file) before and inside the generated class

**Generated lexer**

- [One header](docs/USER_DOCUMENTATION.md#1-a-first-lexer), a class template on the string type
- [Line ends](docs/USER_DOCUMENTATION.md#line-ends) chosen for each lexer object: `\r\n`, `\r`, NEL, LS, PS, VT, FF
- [Line and column](docs/USER_DOCUMENTATION.md#lines-and-columns) of the lexemes, from a given start location if needed
- [Keyword tables](docs/USER_DOCUMENTATION.md#8-keyword-tables), for a smaller lexer
- Minimized automaton, and [tables for the large character sets](docs/USER_DOCUMENTATION.md#size-of-the-generated-code)

## License

The lexers you generate are yours: NanoLexer puts no restriction on their use.

| Part | License |
|---|---|
| The generator: library, `nanolex`, tools, tests, and any file without a notice | [GPL-3.0-or-later](LICENSE), with the exception below |
| The skeleton (`lexer_sk/`) and the example (`example/`) | [MIT-0](LICENSES/MIT-0.txt) |
| The tables of `NanoLexer/UnicodeData.cpp`, derived from the Unicode Character Database | also the [Unicode License v3](LICENSES/Unicode-3.0.txt) |

> As a special exception, the lexers generated by NanoLexer, including the parts of the skeleton and of the generator copied into them, may be used, modified and distributed without restriction, under terms of your choice.

- This exception ([text](LICENSES/NanoLexer-exception.txt)) covers the output of NanoLexer, whether it comes from `nanolex` or from a program using the library. A program linked with the library is itself subject to the GPL when it is distributed; a program that only includes a generated lexer is not.
- A lexer whose rules use `\p{...}` holds sets derived from the Unicode data, to which the Unicode License applies: it asks to keep its notice with the copies or in the documentation.
- `NanoLexer/unistd.h` comes from Flex and keeps its own terms.
