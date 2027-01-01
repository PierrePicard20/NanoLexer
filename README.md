
# NanoLexer

NanoLexer is a library that generates lexers in C++. The code generated is straightforward, small, efficient and human readable as much as possible. The primary goal is the lexing of programming languages but not limited to.

It is already functional and usable even though developments are not complete and the first version is still not published (and not planned).

## How it works

NanoLexer follows a two-step workflow:

```
1. Define tokens with a LexerGenerator instance
          ↓
   generateFiles()
          ↓
2. Generated header (e.g. ArithmeticLexer.h)
          ↓
   Instantiate & use in your application
```

Step 1 is a small standalone program (or build step) that you write once. Step 2 is a header-only template class that you include directly — no additional library needed at that point.

To get started, have a look at the `testgen` subfolder which contains a variety of use cases, and at the `example/` directory for a minimal standalone project using NanoLexer as an external CMake dependency.

---

## Requirements

- C++20 compliant compiler (successfully tested with MSVC 2026; GCC/Clang support planned)
- CMake ≥ 3.8
- Flex
- Bison
- GoogleTest — only required when building tests (`PACKAGE_TESTS=ON`)

When an environment variable VCPKG_ROOT is defined and refers to the path of vcpkg, if the variable USE_VCPKG is true, GoogleTest is searched as a package installed with vcpkg.

On Windows you may use gnuwin32 [bison](https://gnuwin32.sourceforge.net/packages/bison.htm) and [flex](https://gnuwin32.sourceforge.net/packages/flex.htm) packages.

---

## Build & Install

```bash
cmake -B build -DCMAKE_INSTALL_PREFIX=/path/to/install
cmake --build build --config release
cmake --install build
```

To also build the tests:

```bash
cmake -B build -DUSE_VCPKG=ON -DPACKAGE_TESTS=ON -DCMAKE_INSTALL_PREFIX=/path/to/install
cmake --build build
ctest --test-dir build
```

### Integrating into your CMake project

After installation, use `find_package` in your `CMakeLists.txt`:

```cmake
find_package(NanoLexer REQUIRED)
target_link_libraries(my_target PRIVATE NanoLexer::NanoLexer)
```

---

## Examples

### Arithmetic expression lexer

```cpp
try
{
    LexerGenerator lexGen("Arithmetic");

    lexGen.addMacro("[0-9]",                "Digit");
    lexGen.addMacro("{Digit}+",             "Integer");
    lexGen.addMacro("{Integer}\\.{Digit}+", "Float");

    lexGen.addExpression("[a-zA-Z]+",    "id");
    lexGen.addExpression("{Integer}|{Float}", "number");
    lexGen.addVerbatimExpression("+", "op_plus");
    lexGen.addVerbatimExpression("-", "op_minus");
    lexGen.addVerbatimExpression("*", "op_mult");
    lexGen.addVerbatimExpression("/", "op_div");
    lexGen.addVerbatimExpression("(", "open_parenthesis");
    lexGen.addVerbatimExpression(")", "close_parenthesis");
    lexGen.addExpression("[ \t]+", "whitespace");

    lexGen.generateLexer();
    lexGen.generateFiles("cpp", outputPath);  // outputPath: destination directory
}
catch (const NanoLexerException& e)
{
    for (const auto& msg : e.getMessages())
        std::cout << msg << std::endl;
    exit(1);
}
```

... generates the following core automaton algorithm:

```cpp
    // [...]
    struct _nl_State
    {
        // [...]
        bool _nl_main(){
            int _nl_c = _nl_get(); if (_nl_c==eof) goto _nl_eof;
            switch (_nl_c){
            case '\t': case ' ': goto _nl_state1;
            case '(': _nl_lexer->_nl_accept((Lexeme)7); return true;
            case ')': _nl_lexer->_nl_accept((Lexeme)8); return true;
            case '*': _nl_lexer->_nl_accept((Lexeme)5); return true;
            case '+': _nl_lexer->_nl_accept((Lexeme)3); return true;
            case '-': _nl_lexer->_nl_accept((Lexeme)4); return true;
            case '/': _nl_lexer->_nl_accept((Lexeme)6); return true;
            default:
            if (_nl_c>='/'&&_nl_c<='9') goto _nl_state2;
            if ((_nl_c>='A'&&_nl_c<='Z')||(_nl_c>='a'&&_nl_c<='z')) goto _nl_state3;
            }
            return _nl_lexemeFound();
        _nl_state1:
            _nl_lexer->_nl_accept((Lexeme)9);
            _nl_c = _nl_get(); if (_nl_c==eof) goto _nl_eof;
            switch (_nl_c){
            case '\t': case ' ': goto _nl_state1;
            }
            return true;
        _nl_state2:
            _nl_lexer->_nl_accept((Lexeme)2);
            _nl_c = _nl_get(); if (_nl_c==eof) goto _nl_eof;
            switch (_nl_c){
            case '.': goto _nl_state4;
            default:
            if (_nl_c>='0'&&_nl_c<='9') goto _nl_state2;
            }
            return true;
        _nl_state3:
            _nl_lexer->_nl_accept((Lexeme)1);
            _nl_c = _nl_get(); if (_nl_c==eof) goto _nl_eof;
            if ((_nl_c>='A'&&_nl_c<='Z')||(_nl_c>='a'&&_nl_c<='z')) goto _nl_state3;
            return true;
        _nl_state4:
            _nl_c = _nl_get(); if (_nl_c==eof) goto _nl_eof;
            if (_nl_c>='0'&&_nl_c<='9') goto _nl_state5;
            return _nl_lexemeFound();
        _nl_state5:
            _nl_lexer->_nl_accept((Lexeme)2);
            _nl_c = _nl_get(); if (_nl_c==eof) goto _nl_eof;
            if (_nl_c>='0'&&_nl_c<='9') goto _nl_state5;
            return true;
        _nl_eof:
            if (_nl_nbRead==0){
                _nl_lexer->_nl_accept(Lexeme::eof_);
                return true;
            }
            return _nl_lexemeFound();
        }
        // [...]
    };
    // [...]
```

A set of more than 8 intervals (typically a Unicode set) is not written out in each transition: the lexer holds it once, as a table of its intervals, and each transition on it, or on its complement `[^...]`, is one binary search, `if (_nl_inSet(_nl_set0, _nl_c))` (see [ADR 0006](docs/adr/0006-large-sets-as-interval-tables.md)).

### Using the generated lexer

Once `ArithmeticLexer.h` is generated, include it directly — no library linkage required:

```cpp
#include "ArithmeticLexer.h"
#include <iostream>
#include <string>

using ArithmeticLexer = NanoLexer::ArithmeticLexer<std::string>;

int main()
{
    // the lexer reads the string in place: it must outlive the lexer (read a file entirely into a string first)
    std::string input = "3.14 + 2 * (x - 1)";
    ArithmeticLexer lexer(input);

    ArithmeticLexer::Lexeme tok;
    while ((tok = lexer.lex()) != ArithmeticLexer::Lexeme::eof_)
    {
        if (tok != ArithmeticLexer::Lexeme::whitespace_)
            std::cout << lexer.getLexemeName(tok) << " : \""
                      << lexer.getMatchString() << "\"\n";
    }
}
```

### Line ends

By default, only `\n` is a line end. `.` matches any character except `\n`, so it also matches the `\r` of a Windows line end: `.+` on `abc\r\n` gives `abc\r`. Set the option `lineEnds` of the constructor to choose other line ends, each read as a single `\n`:

```cpp
ArithmeticLexer lexer(input, {.lineEnds = ArithmeticLexer::LineEnds::Ascii});
```

The second argument of the constructor is a struct `Options` of the lexer class, written with designated initializers; its other field is `codeUnits` (see [Unicode](#unicode)).

`lineEnds` is a mask of type `LineEnds`, a member of the lexer class. Its bits are independent, and combine with `|`:

| Bit | Line end |
|-----|----------|
| `CrLf` | `\r\n`, one character covering two positions |
| `Cr` | a `\r` **not followed by** `\n` |
| `Nel` | NEL, U+0085 |
| `LsPs` | LS and PS, U+2028 and U+2029 |
| `VtFf` | VT and FF, U+000B and U+000C |

Ready-made combinations:

| Value | Bits | For |
|-------|------|-----|
| `None` (default) | none: `\n` only | |
| `Ascii` | `CrLf \| Cr` | Python, C, Rust |
| `EcmaScript` | `CrLf \| Cr \| LsPs` | JavaScript |
| `CSharp` | `CrLf \| Cr \| Nel \| LsPs` | C# |
| `Uts18` | all | Unicode Technical Standard #18, RL1.6 |

The choice is made for each lexer object; the lexer does not have to be generated again. With a bit on:

- `.`, `[^\n]`, `\n`, `^` and `$` agree on what a line end is: on `abc\r\n` with `CrLf`, `.+` gives `abc`, then `\n` matches `\r\n`; a JavaScript comment `"//".*` stops before a U+2028 with `EcmaScript`.
- The input is not modified: `getMatchString()` still contains the original characters (`\r`, U+2028, ...), and `getMatchLength()` counts their positions.
- With `Cr` but not `CrLf`, the `\r` of `\r\n` is an ordinary character: `.+` on `a\r\nb` gives `a\r`. Use `Ascii` rather than `Cr` alone.
- NEL, LS and PS are code points above U+00FF: they are found in a decoded input (in UTF-8, NEL is the two bytes `C2 85`, LS and PS three bytes) or in a `std::u32string`. The mask applies to the character as the lexer reads it: with the option `codeUnits` on a `std::string`, the byte `0x85` alone is NEL.

> **Warning: with a bit on, a rule naming that character never matches it.** The rules see a single `\n` there, never the original character. With `CrLf`, the pattern `\r\n` never matches the text `\r\n`; with `Cr`, a `\r` not followed by `\n` never matches `\r`; with `LsPs`, `\u{2028}` never matches; with `VtFf`, a blank `[ \t\f\v]` never matches a form feed, which goes to the rule of `\n`. This holds in every context: such a rule is silently dead, with no error or warning, and the character goes to another rule or becomes unknown text. The match string is misleading here: `getMatchString()` does return `\r\n`, but it is the pattern `\n` that matched it.
>
> | Pattern      | Matches `\r\n`, `CrLf` off | Matches `\r\n`, `CrLf` on |
> |--------------|-----|-----|
> | `\r\n`       | yes | **never** |
> | `\n`         | no (only the `\n`) | yes |
> | `\n\|(\r\n)` | yes | yes, through `\n` |
>
> Before turning a bit on, look for its characters in the rules of the lexer (`\r`, `\u{85}`, `\u{2028}`, `\u{2029}`, `\v`, `\f`, and classes containing them). Write line ends as `\n`, or as `\n|(\r\n)` if the lexer must work with and without the option.
>
> (With `CrLf` but not `Cr`, the only text the pattern `\r\n` still matches is `\r\r\n`: a lone `\r`, then a line end.)

> **Warning: `Nel` with `codeUnits` on a `std::string` holding Windows-1252.** The option `codeUnits` reads each byte as the Latin-1 character of the same value, so the byte `0x85` is NEL. In Windows-1252, this byte is the ellipsis `…`: with `Nel` on, every ellipsis is a line end.

### Line and column of a lexeme: `%locations`

With `%locations` in the definitions section (`LexerGenerator::setLocations(true)` with the library), the generated lexer gives the line and column of the current lexeme:

```
%locations
%%
[a-z]+      %name word
[ \t\n]+    {}
```

```cpp
std::string input = "ab cd\n  ef";
WordsLexer lexer(input);
while (lexer.lex() != WordsLexer::Lexeme::eof_)
{
    WordsLexer::Location begin = lexer.getBeginLocation(), end = lexer.getEndLocation();
    std::cout << lexer.getMatchString() << " " << begin.line << ":" << begin.column << "-" << end.line << ":" << end.column << "\n";
}
// ab 1:1-1:3
// cd 1:4-1:6
// ef 2:3-2:5
```

- `getBeginLocation()` is the location of the first character of the lexeme, `getEndLocation()` the one just after its last character. As `getMatchString()`, they describe the current lexeme until the next call to `lex()`, unknown text included, and the end follows `less()`, `get()` and `unget()`. At the end of the input (`eof_`), both are the location after the last character.
- Lines and columns start at 1. **A column counts characters**, as the rules read them (see [Unicode](#unicode)): it is neither a position in the string nor a displayed width. A tab is one character, and so are a wide character and a combining accent. A byte order mark counts too: the text after it starts at 1:2.
- A new line starts after each `\n`, and after the other line ends chosen by the [option](#line-ends) `lineEnds`. Without the option, the `\r` of `\r\n` is the last character of its line, and a `\r` alone does not end a line.
- The automaton is the same. A lexeme begins where the previous one ends: `lex()` locates the end of each lexeme, ignored ones included, by reading its text a second time, so the option has a cost even if no location is asked for. A lexeme is not read again for each call to `getEndLocation()`, unless an action moves its end.
- Although `const`, `getEndLocation()` is **not thread-safe**: two threads may not call it on the same lexer at the same time.

Two more constructors take a start location, for a text that is a fragment of a larger one (a script in an HTML page):

```cpp
WordsLexer lexer(input, { 12, 9 });                                                 // begins at line 12, column 9
WordsLexer lexer(input, {.lineEnds = WordsLexer::LineEnds::Ascii}, { 12, 9 });
```

- The start column applies to the first line only: the next line begins at column 1.
- **The start column acts on the anchor `^`**: if it is greater than 1, the input begins in the middle of a line, and a rule `^r` does not match there. It has no other effect on the lexemes.
- The line and the column must be at least 1: an `assert` checks it in Debug.
- `WordsLexer lexer(input, {})` does not compile with `%locations`: `{}` may be the options or the start location. Write `WordsLexer lexer(input)`.

In the actions, both are called without prefix, as `getMatchString()`:

- the main-context actions, including the default, unknown and end-of-input actions, may call both;
- the actions of a pushed context, including its `<<UNKNOWN>>`, may call `getBeginLocation()` only: it is the beginning of the whole lexeme (the `/*` of a comment), not of the match of the rule. `getEndLocation()` fails an `assert` in Debug, as the generated code may already have read the character after the match.

### Giving the end of a lexeme back: `less`

Next to `getMatchString()` and `getMatchLength()`, an action of the main context can call `less(n)`, as `yyless(n)` in Lex: the lexeme keeps its first `n` positions, and the rest of the matched text is read again by the next call to `lex()`. `getMatchString()` and `getMatchLength()` then return the shortened lexeme, in the action and to the caller of `lex()`.

```
[0-9]+\.\.        %name bound   { less(getMatchLength() - 2); return getAcceptedLexeme(); }
[0-9]+\.[0-9]*    %name number
[0-9]+            %name integer
\.\.              %name dots
```

On `1..2`, the rule `bound` matches `1..` and keeps `1`: the lexemes are `bound "1"`, `dots ".."`, `integer "2"`.

- `n` is unsigned and counts positions of the input, as `getMatchLength()` does.
- `n` greater than `getMatchLength()` gives nothing back (and fails an `assert` in Debug).
- A character is never cut: if `n` falls inside a character of several positions, the whole character is given back. Such a character is a UTF-8 sequence or a UTF-16 surrogate pair (see [Unicode](#unicode)), or a `\r\n` with the line end `CrLf` (see [Line ends](#line-ends)): a line end of several positions is given back whole. On `abc\r\n`, the rule `[a-z\r]+\n` with `less(getMatchLength() - 1)` keeps `abc` with `CrLf`, `abc\r` without it.
- **A lexeme of length 0 makes `lex()` loop forever**: the same rule matches the same text again, since an action cannot change which rules apply. This happens with `less(0)`, and also when `n` falls inside the first character: `less(1)` on a lexeme `\r\n` with `CrLf`, or on a lexeme `é` in UTF-8. An `assert` reports it in Debug; the behavior is the same without it.
- `less` may be called in the actions of the main-context rules (pushing rules included), in the default action and in the unknown action. Not in the end-of-input action (the lexeme has length 0), not in an action of a pushed context, and not from outside the lexer: an `assert` checks it in Debug.
- In the action of a pushing rule, the text given back may include text read by the pushed context: the effects of that context's actions are kept, they are not undone.
- In the action of a rule `r/s`, the lexeme is already `r` alone: `less` shortens `r`.
- `less` is a member of the lexer state: in an action or in `%state` code, it hides `std::less` for an unqualified use, even after `using namespace std;`. Write `std::less` there.

To keep only a part of a lexeme as its value (the text of a string literal without its quotes), cut the `string_view` returned by `getMatchString()`: `less` gives text back to the input, it is not meant for that.

### Reading past the match: `get` and `unget`

Some lexemes cannot be described by a regular expression: in a C++ raw string literal `R"delim( ... )delim"`, the closing sequence depends on the opening one. An action of the main context can read past its match with `get()` and give characters back with `unget()`:

- `int get()` reads the next character, which becomes part of the lexeme: `getMatchString()` and `getMatchLength()` include it, in the action and to the caller of `lex()`. At the end of the input, it returns `eof`, a constant of the lexer class (-1), and does not move. Compare with `eof`, not with `Traits::eof()`, which is the character U+FFFF for a 16-bit `CharT`.
- `void unget()` gives back the last character read. The next call to `lex()` reads it again.

The rule below matches the opening `R"delim(`, then reads up to `)delim"`. When the closing sequence is missing, it gives back everything it read: the lexeme is the opening alone, and the rest of the text is lexed again.

```
%type Token
R\"[a-z]*\(     {
                    const std::size_t openLength = getMatchString().size();
                    const std::string close = ")" + std::string(getMatchString().substr(2, openLength - 3)) + "\"";
                    int read = 0;
                    for (int c = get(); c != eof; c = get())
                    {
                        read++;
                        auto text = getMatchString();
                        if (text.size() >= openLength + close.size() && text.ends_with(close))
                            return Token{ Kind::raw, std::string(text) };
                    }
                    while (read-- > 0)
                        unget();
                    return Token{ Kind::unterminated, std::string(getMatchString()) };
                }
```

On `R"x(a)y")x" b`, the lexemes are `R"x(a)y")x"` (the `)y"` inside closes a raw string of delimiter `y`, not this one), then `b`. On `R"x(ab cd`, they are `R"x(` (unterminated), `ab`, `cd`. `less(openLength)` would give back the same text as the `unget()` loop.

- `get()` reads one character, which may cover several positions: a UTF-8 sequence or a UTF-16 surrogate pair (see [Unicode](#unicode)), or a line end of several positions, read as `\n` (see [Line ends](#line-ends)). `unget()` gives the whole character back: `unget()` counts characters, where `less(n)` counts positions.
- `get` and `unget` have the scope of `less`: the actions of the main-context rules (pushing rules included: their action runs after the pushed context has returned), the default action and the unknown action. Not the end-of-input action, not an action of a pushed context (the generated code there may already have read the character after the match: a `get()` would desynchronize the scan), and not from outside the lexer: an `assert` checks it in Debug.
- `unget()` never steps back before the beginning of the lexeme: an `assert` checks it in Debug.
- **Do not call `unget()` after a `get()` that returned `eof`**: `get()` did not move, so `unget()` would give back a real character of the lexeme. This misuse is not detected. Test the value returned by `get()` before giving it back.
- **A lexeme left empty makes `lex()` loop forever**, as with `less(0)`: the same rule matches the same text again. An `assert` in `lex()` reports it in Debug.
- What the action did before an `unget()` is not undone.
- `get` and `unget` are members of the lexer state: in an action or in `%state` code, `get` hides `std::get` for an unqualified use, even after `using namespace std;`: `get<0>(t)` does not compile there, write `std::get<0>(t)`. A `%state` member cannot be named `get` or `unget`. A context can still be named `get`.
- `eof` is a constant of the lexer class: a `%state` member named `eof` hides it in the actions and in `%state` code (the generated code is not affected, it tests an internal name). Write the lexer class name before it there, or choose another name.

### Reporting another lexeme: `accept` and declared lexemes

Without `%type`, `lex()` returns an element of the `Lexeme` enum, which has `unknown_`, `eof_` and the lexemes of the main-context rules. An action that recognizes another lexeme than its rule declares it with `%lexeme` in the definitions section, and reports it with `accept()`:

```
%lexeme regex
%state {
    bool regexAllowed = true;   // a '/' here starts a regular expression: no operand before it
}
%%
[a-z]+      %name id        { regexAllowed = false; return getAcceptedLexeme(); }
[=;]        %name op        { regexAllowed = true; return getAcceptedLexeme(); }
\/          %name slash     {
                                if (regexAllowed)
                                {
                                    for (int c = get(); c != eof && c != '\n'; c = get())
                                        if (c == '/')
                                        {
                                            regexAllowed = false;
                                            accept(Lexeme::regex_);
                                            return getAcceptedLexeme();
                                        }
                                    less(1);
                                }
                                regexAllowed = true;
                                return getAcceptedLexeme();
                            }
[ \t\n]+                    {}
```

On `a = /b/ ; c / d`, the lexemes are `id_`, `op_`, `regex_` (`/b/`), `op_`, `id_`, `slash_` (`/`), `id_`.

- `%lexeme name...` takes one or more names separated by blanks; several lines are allowed. With the library, call `LexerGenerator::declareLexeme(name)` once per name.
- A declared lexeme is the element `name_` of `Lexeme`, after the lexemes of the rules, in order of declaration. It has no rule and no state: the automaton and the ids of the rules do not change. `getLexemeName()` returns its name, `getLexemeExpression()` returns `<DECLARED>`. As a macro, it belongs to no context.
- Its name must be an identifier, not `eof` nor `unknown`, not starting with `_lexeme_` (reserved for the generated names `_lexeme_N`), declared once, and not the name of a main-context rule (given by `%name` or generated, such as `if`). A declared lexeme that no action reports is neither an error nor a warning: the actions are not analysed.
- `void accept(Lexeme l)` makes `l` the accepted lexeme: `getAcceptedLexeme()` returns it, in the action and to the caller of `lex()`. Any element but `eof_` is allowed: a declared lexeme, the lexeme of another rule (to reclassify the text), or `unknown_`. From the unknown action, accepting a lexeme reclassifies the unknown text. From a rule, `accept(Lexeme::unknown_)` makes the text unknown, without running the unknown recovery nor the unknown action.
- `accept` has the scope of `less`: the actions of the main-context rules (pushing rules included), the default action and the unknown action. Not the end-of-input action, not an action of a pushed context, and not from outside the lexer. An `assert` checks it in Debug, and also that `l` is not `eof_`.
- `accept` does not return from `lex()`: an action still returns a value, `getAcceptedLexeme()` without `%type`. With `%type`, declared lexemes are rarely needed: the action returns a token of its own type.
- `accept` is a member of the lexer state: a `%state` member cannot be named `accept`.

### Rules never accepted

At equal length, the first rule wins: a rule all of whose matches are also matches of rules before it is never accepted (a *hidden rule*).

```
%%
[a-z]+    %name id
if
```

Such a rule is removed from the automaton of its context (main or pushed), and nanolex prints a warning at its line, naming the rules accepted in its place:

```
file.nl(3): warning: rule 'if' is removed from the automaton: it is never accepted, the rule 'id' before it matches all its texts
```

- The lexer is the same with or without the rule: the fix is to delete it, or to move it before the rules named.
- The check is exact: a rule accepted for a single text, or only at one place of a line, is kept without a warning. After `^[a-z]+`, the rule `do` is accepted in the middle of a line.
- The lexeme of the rule stays in the `Lexeme` enum: an action may report it with [`accept`](#reporting-another-lexeme-accept-and-declared-lexemes). For a lexeme that only actions report, a declared lexeme says it without a rule.
- A rule that matches no text at all (`[[a]--[a]]`) gets no warning.
- As for every warning, the lexer is generated, unless nanolex runs with `-Werror`: it then writes no file and exits with 1. With the library, `LexerGenerator::getWarnings()` lists the warnings after `generateLexer()`.

### Keywords in a table: `%keywords_table`

Each keyword written as a rule of its own (`if`, `while`, ...) before an identifier rule adds states to the automaton, and code to the generated lexer. With `%keywords_table` in the definitions section (`LexerGenerator::setKeywordsTable(true)` with the library), the keywords leave the automaton: the lexer matches the identifier rule, then looks its match up in a table of the keywords (a `std::unordered_map`) built once.

```
%keywords_table
%%
if
while
[a-zA-Z_][a-zA-Z_0-9]*      %name identifier
[ \t\n]+                    {}
```

The lexer is the same, only smaller: the same lexemes (`if_` for `if`, `identifier_` for `iff`), and the action that runs for a keyword is its own, or the default action, never the one of the identifier rule. On the C++ lexer of the tests (73 keywords), the main context goes from 372 states to 26, the header from about 4000 lines to about 1200. Off by default.

A rule is a *keyword* when it matches a single text (`if`, `"if"`, `char16_t`), or a text whatever its case (`(?i:select)`), also matched by a rule after it: its *host rule*, the rule that would match the text if the keyword's rule did not exist. A keyword is put in the table of its host rule when:

- no rule before it matches its text;
- its text is printable ASCII (from space to `~`): such a character is one code unit whatever `CharT`, and it is never a line end, so the table finds the text whatever the options of the lexer;
- neither it nor its host rule has a push, a trailing context or an anchor (`^`, `$`). The keyword may have an action.

A case-insensitive keyword (`(?i:select)`, see [Case-insensitive groups](#case-insensitive-groups)) is put in a table on three more conditions:

- all its letters are case-insensitive: `(?i:utf8)` is accepted, `(?i:end)If` is not;
- all its case variants (`select`, `SELECT`, `Select`...) have the same host rule: `[a-zA-Z]+` is a host rule for `(?i:select)`, `[a-z]+` is not;
- no rule before it that stays in the automaton matches one of its case variants: `[A-Z]+` before `(?i:select)` wins on `SELECT`. An exact keyword before it that goes in the table too is no obstacle: with `If` then `(?i:if)`, `If` gives the first lexeme, `if` and `IF` the second.

Rules [never accepted](#rules-never-accepted) are removed first: with `(?i:if)`, `if`, `[a-zA-Z]+`, the second rule is removed with a warning, and the first goes in the table of the third.

A keyword written by hand as `[sS][eE][lL]...` is not recognized as one: write it with a group.

A lexer may have several host rules (`[a-z]+` for `if`, `[A-Z]+` for `END`), each with its keywords; the generated lexer keeps all the exact keywords in one table and all the case-insensitive ones in another, looked up only after a match of a host rule (a rule `r$` at the end of the input may match the text of a keyword: it is not looked up). Only the main context has keyword tables. A keyword that has a host rule but cannot be put in its table stays in the automaton, and nanolex prints an information message at its line, with the reason (`file.nl(4): info: ...`): not a warning, `-Werror` ignores it. With the library, `LexerGenerator::getInfos()` lists them after `generateLexer()`. `getDebugString()` shows each table after the states of the main context: `keywords(3):if->1,(?i:while)->2;` (the id of the host rule, then each keyword and its id).

---

## Contexts

NanoLexer supports contexts that can be pushed and popped. This extends the expressive power of patterns, which is required to match symmetric constructs common in programming languages, such as strings and multiline comments.

Here is an example that illustrates the use of a context to match C multiline comments:

```cpp
try
{
    LexerGenerator lexGen("Comments");

    // Without a newContext() call, expressions are added to the main context.
    lexGen.addExpression("\\/\\*", "multilineComment") // match the opening '/*'
        ->setPushContext("Comment");                  // push the 'Comment' context

    // After newContext(), expressions are added to that context.
    lexGen.newContext("Comment");
    lexGen.addExpression("[^\\*]+",  "comment1");     // any character but '*'
    lexGen.addExpression("\\*[^\\/]","comment2");     // '*' not followed by '/'
    lexGen.addExpression("\\*\\/",  "comment3")       // closing '*/' => pop context
        ->setPopAction();

    lexGen.generateLexer();
    lexGen.generateFiles("cpp", outputPath);
}
catch (const NanoLexerException& e)
{
    for (const auto& msg : e.getMessages())
        std::cout << msg << std::endl;
    exit(1);
}
```

A pushed context chooses its matches as the main context does:

- **The longest match wins, and a longer one that fails is given back.** With the rules `[0-9]` and `[0-9]\.\.[0-9]`, the lexer reads `1.` in `1.a` hoping for a range such as `1..5`; at the `a`, it goes back to `1`, and the next match starts at the `.`. The context fails only when there is no complete match to go back to: its failure action (`<<UNKNOWN>>`, `addOnCurrentContextFailure()`) runs only then.
- **A complete match is accepted at the end of the input**: a pop rule `[a-z]+` pops there. The action of a rule that does not pop runs, then the context fails, as nothing closes it.
- **A match is final once chosen.** No action has run for the longer match given up, so there is nothing to undo.
- **A failed push is final in a pushed context**: if the context pushed by a rule fails, the context of this rule fails too, without trying a shorter match. Otherwise, unclosed nested contexts would be read again at each level, in exponential time. The main context differs: after a failed push, it goes back to its last accepted lexeme, if any.

Both kinds of context go back to a shorter match of a pushing rule, and push its context then: with a pushing rule `<` and a rule `"<!--"`, `<!a` is read as `<`, and the pushed context reads `!a`. In the main context, for this *late push*:

- The last complete match is chosen, whether its rule pushes or not: with another rule `<=`, a failed `<==>` goes back to `<=`, not to `<`.
- If the late push succeeds, the pushing rule is accepted, as after any push.
- If it fails, the lexer goes back to its last accepted lexeme, and the effects of the pushed context on the `%state` members are undone. Without accepted lexeme, the text is unknown. With the default recovery, the unknown text ends where the pushed context failed, which may be before the furthest character read.
- Only one push is tried: if it fails, the shorter match of another pushing rule is not.

The example above generates:

```cpp
    // [...]
    struct _nl_State
    {
        // [...]
        bool _nl_main(){
            int _nl_c = _nl_get(); if (_nl_c==eof) goto _nl_eof;
            switch (_nl_c){
            case '/': goto _nl_state1;
            }
            return _nl_lexemeFound();
        _nl_state1:
            _nl_c = _nl_get(); if (_nl_c==eof) goto _nl_eof;
            switch (_nl_c){
            case '*': if (_nl_ctx_Comment()){ _nl_lexer->_nl_accept((Lexeme)1); return true;}else return _nl_lexemeFound();
            }
            return _nl_lexemeFound();
        _nl_eof:
            if (_nl_nbRead==0){
                _nl_lexer->_nl_accept(Lexeme::eof_);
                return true;
            }
            return _nl_lexemeFound();
        }

        bool _nl_ctx_Comment(){
            int _nl_c;
        _nl_state0:
            _nl_c = _nl_get(); if (_nl_c==eof) return false;
        _nl_state0_noread:
            switch (_nl_c){
            case '*': goto _nl_state2;
            default:
            goto _nl_state1;
            }
            return false;
        _nl_state1:
            _nl_c = _nl_get(); if (_nl_c==eof) return false;
            if (!((_nl_c=='*'))) goto _nl_state1;
            goto _nl_state0_noread;
        _nl_state2:
            _nl_c = _nl_get(); if (_nl_c==eof) return false;
            switch (_nl_c){
            case '/': return true;
            default:
            goto _nl_state0;
            }
            return false;
        }
        // [...]
    };
    // [...]
```

---

## Supported patterns

| Pattern         | Description |
|-----------------|-------------|
| `x`             | Match the character `x` |
| `.`             | Any character (code point) except newline |
| `[xyz]`         | Either `x`, `y`, or `z` |
| `[abj-oZ]`      | Either `a`, `b`, any letter from `j` through `o`, or `Z` |
| `[^A-Z]`        | Any character except those in the interval `A-Z` |
| `[^A-Z\n]`      | Any character except an uppercase letter or a newline |
| `[[a-z][0-9]_]` | Nested classes: the same as `[a-z0-9_]` |
| `[A--B]`, `[A&&B]` | Difference: a character of the class `A` that is not in the class `B`; intersection: a character of both (see [Set operations](#set-operations)) |
| `x*`            | Zero or more `x`'s. A match is never empty: the rule `x*` alone needs at least one `x` |
| `x+`            | One or more `x`'s |
| `x?`            | Zero or one `x` (optional) |
| `x{2,5}`        | Between two and five `x`'s |
| `x{2,}`         | Two or more `x`'s |
| `x{4}`          | Exactly four `x`'s |
| `{name}`        | Expansion of the macro `name` |
| `"text"`        | The text `text`: only `"` and the escapes are special (see below) |
| `\X`            | If `X` is `a b f n r t v`: ANSI-C escape. If `X` is one of `d D s S w W p P u x` or an octal digit `0`-`7`: see below. Otherwise: literal `X` (used to escape operators such as `*`) |
| `\0`            | Null character (U+0000): an octal escape |
| `\267`          | Character with octal value 267 (U+00B7): 1 to 3 octal digits, as many as possible (`\1234` is `\123` then `4`), at most `\377` |
| `\x3d`          | Character with hexadecimal value `3d`: exactly two hex digits |
| `\u{4E2D}`, `\x{4E2D}` | Code point U+4E2D: 1 to 6 hex digits, at most `10FFFF` (see [Unicode](#unicode)) |
| `é`             | A non-ASCII character, written in UTF-8: one code point (see [Unicode](#unicode)) |
| `(r)`           | Match the expression `r` |
| `(?i:r)`        | Match the expression `r` without regard to case (see [Case-insensitive groups](#case-insensitive-groups)) |
| `ab`            | Concatenation: `a` followed by `b` |
| `a\|b`          | Alternative: either `a` or `b` |
| `r/s`           | `r`, only when it is followed by `s` (see [Trailing context](#trailing-context)) |
| `^r`            | `r`, only at the beginning of a line or of the input (see [Beginning of line](#beginning-of-line)) |
| `r$`            | `r`, only at the end of a line or of the input (see [End of line](#end-of-line)) |
| `[:alpha:]`     | Alphabetic characters (`[A-Za-z]` in C/ASCII locale) |
| `[:blank:]`     | Blank characters: space and tab |
| `[:digit:]`     | Digits, equivalent to `[0-9]` |
| `[:xdigit:]`    | Hexadecimal digits, equivalent to `[0-9A-Fa-f]` |
| `[:lower:]`     | Lower-case letters, equivalent to `[a-z]` |
| `[:upper:]`     | Upper-case letters, equivalent to `[A-Z]` |
| `[:print:]`     | Printable characters: `[:alnum:]`, `[:punct:]`, and space |
| `[:punct:]`     | Punctuation characters |
| `[:cntrl:]`     | Control characters (octal 000–037 and 177 in ASCII) |
| `[:graph:]`     | Graphical characters: `[:alnum:]` and `[:punct:]` |
| `\w`, `\W`      | A word character `[0-9A-Za-z_]`; any character but a word character |
| `\d`, `\D`      | A digit `[0-9]`; any character but a digit |
| `\s`, `\S`      | A space `[\t\n\v\f\r ]`; any character but a space |
| `\p{Lu}`, `\P{Lu}` | A character with a Unicode property; any character without it (see [Unicode properties](#unicode-properties)) |

Between double quotes, every character stands for itself: `"a*"` is `a` followed by `*`, `"{L}"` is the three characters `{L}` (not the macro `L`), `"[:digit:]"` is the nine characters `[:digit:]`, `"$"` and `"^"` are the characters `$` and `^`. Only two characters are special there:

- `"` ends the string. A quote left open at the end of the expression is an error.
- `\` starts an escape. The character escapes keep their meaning: `\n`, `\t`, `\v`, `\b`, `\r`, `\f`, `\a`, octal (`\0`, `\267`), `\x3d`, `\u{...}` / `\x{...}`, `\"` (the character `"`), `\\` (the character `\`), and `\X` for any other `X` is `X`. The class escapes `\d`, `\w`, `\s`, `\D`, `\W`, `\S`, `\p{...}`, `\P{...}` are an error between quotes: write `"\\d"` for the text `\d`, or move the class out of the quotes.

Inside brackets, `"` is an ordinary character: `["]` matches `"`, `[a"b]` matches `a`, `"` or `b`. `addVerbatimExpression(text)` matches exactly `text`, whatever it contains.

> Earlier versions interpreted more between quotes: `"\d"` was a digit, `"{name}"` expanded the macro, `"[:digit:]"` was a digit, an unterminated quote was accepted, and `addVerbatimExpression()` did not escape its argument (`addVerbatimExpression("\\d")` matched a digit). Such rules now match the text, or are reported as errors.

> Earlier versions did not read octal escapes: `\0` to `\7` were the digits, so `\0` matched `0` and `\267` the text `267`. A rule that writes them for a digit now matches another character, without any error up to `\377`, and is an error above: write the digit without `\`. `\8` and `\9` are still the digits.

The predefined classes (all those above but `\p{...}` and `\P{...}`) are ASCII only, also in a lexer over code points: `\d` is `[0-9]` and does not match `٣` (see [ADR 0004](docs/adr/0004-predefined-classes-stay-ascii.md)). Their negations (`\W`, `\D`, `\S`, and `[^...]`) include every code point outside them.

The classes can also appear inside a character set, mixed with characters and intervals. A negated class stands there for the same characters as outside it: `[a\W]` is `a` or any character but a word character, `[^\W]` is `\w`, and `[^\Wa]` is a word character other than `a`.

Operators bind, from tightest to loosest: the postfix operators `*`, `+`, `?`, `{n}`, `{n,}`, `{n,m}`; then concatenation; then alternation `|`; then the trailing context `/` and the final `$`; then the initial `^`. So `ab|cb` is `(ab)|(cb)`, `if|else` is `(if)|(else)` and `ab*|c` is `(a(b*))|c`. A macro `{name}` is an atom, whatever its content: with `M` defined as `a|b`, `x{M}` is `x(a|b)`.

> Earlier versions bound `|` tighter than concatenation: `ab|cb` meant `a(b|c)b`. A rule written for that precedence now matches other text, without any error: check the rules that have a sequence on one side of a `|`, and add parentheses where needed.

### Set operations

A bracketed class may contain others, at any depth, and two operators between classes: the difference `--` and the intersection `&&`.

| Expression | Characters |
|------------|------------|
| `[[a-z]--[aeiou]]` | The lower-case consonants |
| `[\p{L}--\p{sc=Greek}]` | The letters that are not Greek |
| `[\p{ID_Continue}&&\p{ASCII}]` | `[0-9A-Za-z_]` |
| `[\p{L}\p{Nd}--[aeiou]]` | The letters and digits but the five vowels |
| `[^[a-z]--[aeiou]]` | Any character but a lower-case consonant |

- **An operand is a class**: a bracketed class, a predefined class or a Unicode property class. A character or an interval is not one: write `[\w--[_]]`, not `[\w--_]`, and `[[a-z]--[aeiou]]`, not `[a-z--[aeiou]]` nor `[a-z--aeiou]`, which are errors.
- **The operators have the same precedence and apply from left to right**: `[A--B&&C]` is `[[A--B]&&C]`, and `[A--B--C]` removes `B`, then `C`.
- **Nothing may follow a right operand but another operator.** `[\p{L}--\p{Lu}\p{Nd}]` is an error, because it has two readings: "the letters but the upper-case ones, and the digits", or "the letters but the upper-case ones and the digits". Tools disagree on which one is right, so say it with brackets: `[[\p{L}--\p{Lu}]\p{Nd}]` or `[\p{L}--[\p{Lu}\p{Nd}]]`. A blank between brackets is a character: `[[a-z]--[x] ]` is an error too. Several classes *before* the first operator are allowed, since both readings agree there: they are the left operand.
- **`^` applies to the result of the whole class**: `[^A--B]` is any character but those of `[A--B]`.
- **An empty result is accepted**, without any message: a rule `[[a]--[a]]` never matches, as `\P{Any}`.
- Inside brackets, `\-` and `\&` are the characters; a single `&` is an ordinary character too. Outside brackets and between quotes, `--` and `&&` are not operators.
- The other operators of UTS #18, `||` (union) and `~~` (symmetric difference), do not exist: juxtaposition is the union, `~~` is two characters `~`, and an unescaped `|` between brackets is an error.
- `[:name:]` between brackets is always a POSIX class: with an unknown name (`[[:alhpa:]]`), it is an error, not a nested class.

> **Earlier versions read `&&` inside brackets as the character `&`.** `[&&]` and `[a-z&&b]` are now errors, but **`[\w&&\d]` changes meaning without any error**: it was a word character or `&`, and is now a digit. Write `\&` for the character: `[\w\&\d]`.
>
> `[:alpha:]` was not recognized: `[[:alpha:]]` was an error, and `[:alpha:]` outside other brackets was any of the characters `:`, `a`, `l`, `p`, `h`. It is now the class of the letters.

### Case-insensitive groups

`(?i:r)` matches `r` without regard to case. It is a group as `(r)`: it may be a whole rule or a part of one, and only its inside is affected.

```
(?i:select)                 %name select
(?i:"end-if")               %name endIf
0(?i:x[0-9a-f]+)            %name hexNumber
```

- **Each character is closed under case**, however it is written (`a`, `\x61`, `\u{E9}`, in a quoted string): `(?i:if)` is `[iI][fF]`. So are the characters and the intervals inside brackets: `(?i:[a-e_])` is `[a-eA-E_]`.
- **The predefined classes and `\p{...}` are not**: `(?i:[[:lower:]])` is `[a-z]`, `(?i:\p{Lu})` is `\p{Lu}`.
- The closure comes before the complements and the [set operations](#set-operations): `(?i:[^a])` is `[^aA]`, `(?i:[[a-z]--[aeiou]])` is `[[a-zA-Z]--[aeiouAEIOU]]`.
- **A macro used in a group is case-insensitive there**, as if its text were written in the group: `(?i:{KW})`. Elsewhere the same macro stays case-sensitive.
- Two characters are equivalent when Unicode gives them the same simple case folding, but **an ASCII character is never equivalent to a non-ASCII one**: `(?i:é)` matches `É`, `(?i:σ)` matches `Σ` and `ς`, but `(?i:s)` does not match `ſ` (U+017F) and `(?i:k)` does not match the Kelvin sign (U+212A). Otherwise `ſelect` would be the keyword `select` (see [ADR 0007](docs/adr/0007-case-insensitivity-separates-ascii.md)).
- One character always matches one character: `(?i:ß)` matches `ẞ`, not `SS`. The Turkish `İ` and `ı` are equivalent to no other letter.
- A rule without name that is a group of ASCII letters only gets these letters as its name, as written: `(?i:select)` is `select_`, `(?i:SELECT)` is `SELECT_`. So `select` and `(?i:select)` in the same context need a `%name` for one of them. Any other rule with a group gets `_lexeme_N`.
- `^`, `/` and the final `$` are written outside the group: `^(?i:rem)`, `(?i:end)$`.
- The other forms of other tools, `(?i)`, `(?-i:r)` and `(?:r)`, do not exist: they are syntax errors.

### Trailing context

`r/s` matches `r` only when it is followed by `s`. The lexeme is `r` only: `s` is given back to the input before the action, the push or the pop of the rule, and the next match starts with it.

```cpp
lexGen.addExpression("[0-9]+/\\.\\.",    "bound");     // "1..2" gives "1", "..", "2"
lexGen.addExpression("[0-9]+\\.[0-9]*",  "number");    // "1.5" is a number
lexGen.addExpression("[0-9]+",           "integer");
lexGen.addExpression("\\.\\.",           "dots");
```

- `/` applies to the whole rule: `a|b/c|d` is `(a|b)/(c|d)`. It can appear only once in a rule, and neither inside parentheses nor in a macro.
- The longest match and the priority between rules use the length of `r` and `s` together: above, `bound` wins over `number` on `1..`, as it reads three characters and not two.
- `r` or `s` must have a fixed length, the same for all the texts it matches: `a+/bc` and `ab/c+` are valid, `a+/b+` is an error. `*`, `+`, `?`, `{n,}` and `{n,m}` do not have a fixed length, nor does an alternative between texts of different lengths. `r` must not match the empty text (`a*/b` is an error).
- With the [line ends](#line-ends) chosen by the option `lineEnds`, `[a-z]+/\n` gives back the whole line end: `\r\n` with `CrLf`, the three bytes of LS in UTF-8 with `LsPs`.
- When `s` fails, the lexer goes back to the shorter match, in a pushed context too (see [Contexts](#contexts)): with only `bound`, `integer` and a rule for `.`, `1.5` gives `1`, `.`, then `5`.

To match the character `/` itself, write `\/`, `"/"` or `[/]`, or use `addVerbatimExpression()`.

> **Warning: `/` was an ordinary character in earlier versions.** A rule written then with an unescaped `/` either becomes an error (`/\*`: nothing before the `/`), or changes meaning **without any error**: `and/or` now matches `and`, only when `or` follows. Look for `/` in the rules of the lexer, and write `\/` where the character is meant.

### End of line

A `$` that is the last character of a rule is an anchor: `r$` matches `r` only when it is followed by `\n` or by the end of the input. The line end is not part of the lexeme: the `\n` is given back to the input before the action, the push or the pop of the rule, and the next match starts with it.

```cpp
lexGen.addExpression("[a-z]+$",      "last_word");    // "ab cd\n" gives "ab", " ", "cd", "\n"
lexGen.addExpression("[a-z]+",       "word");
lexGen.addExpression("\"//\".*$",    "comment");      // a comment, without its line end
lexGen.addExpression("[ \\n]",       "blank");
```

- `$` applies to the whole rule: `a|b$` is `(a|b)$`. It cannot be used with a trailing context (`a/b$` is an error) nor end a macro, and `r` must not match the empty text (`$` alone and `a*$` are errors).
- In the longest match, the line end counts as one character, and so does the end of the input: above, `last_word` wins over `word` in both cases, whatever the order of the rules.
- `$` knows only `\n` by itself: `[a-z]+$` matches before `\r\n`, a lone `\r`, NEL, LS, PS, VT or FF only with the [option](#line-ends) `lineEnds` that reads it as `\n`.
- In a pushed context, a rule `r$` also matches at the end of the input, where it wins over a match of the same length without `$`. A pushing rule `r$` fails there, as the pushed context has nothing to read.
- Everywhere else, `$` is an ordinary character: `a$|b`, `(a$)`, `a$/b`.

> **Pitfall:** do not end a `//` comment by a pop rule `[^\n]+$` in a context of its own. It needs at least one character, so an empty comment (`//` just before a line end) makes the context fail. The single rule `"//".*$` handles both.

To match the character `$` itself at the end of a rule, write `\$`, `"$"` or `[$]`, or use `addVerbatimExpression()`.

> **Warning: a final `$` was an ordinary character in earlier versions.** A rule written then that ends with an unescaped `$` changes meaning **without any error**: `a$` now matches `a` at the end of a line, and `$$` the character `$` at the end of a line. `$` alone becomes an error, as does a macro ending with `$`. Look for the rules ending with `$`, and write `\$` where the character is meant.

### Beginning of line

A `^` that is the first character of a rule is an anchor: `^r` matches `r` only when the match starts at the beginning of the input or just after a `\n`. (With [`%locations`](#line-and-column-of-a-lexeme-locations), a start column greater than 1 means that the input does not begin a line.)

```cpp
lexGen.addExpression("^#[a-z]+",     "directive");    // "#if #if\n" gives directive "#if", " ", text "#if", "\n"
lexGen.addExpression("[a-z#]+",      "text");
lexGen.addExpression("[ \\n]",       "blank");
```

- `^` applies to the whole rule: `^a|b` is `^(a|b)`. It combines with the other operators: `^r/s`, `^r$`.
- At the beginning of a line, the rules with and without `^` compete as usual: the longest match, then the first rule.
- Only the character before the match counts, whatever was done with it: part of another lexeme, unknown text, or read in another context.
- In a pushed context, the match is the one of the rule, not the whole lexeme: a rule `^\*` finds the `*` at the beginning of the lines of a multi-line comment. Just after the text that opened the context, it matches only if this text ends with `\n`.
- A line also begins after `\r\n` (it ends with `\n`), and after any other line end chosen by the [option](#line-ends) `lineEnds`. Without the bit `Cr`, a `\r` alone is not a line end.
- Anywhere else in a rule (`a|^b`, `(^a)`), and in a macro, an unescaped `^` outside brackets is an error, as is `^` alone.

To match the character `^` itself, write `\^` or `"^"`, or use `addVerbatimExpression()`.

### Unicode

The characters of the rules are Unicode code points, from U+0000 to U+10FFFF. NanoLexer is meant for lexers of programming languages: where a Unicode convention and the needs of such a lexer disagree, the latter win.

```cpp
lexGen.addExpression("[\\u{4E00}-\\u{9FFF}]+", "han");     // CJK ideographs
lexGen.addExpression("\\x{1F600}",             "grinning");
lexGen.addExpression("caf\xC3\xA9",            "cafe");     // "café", written in UTF-8
```

- A code point is written `\u{...}` or `\x{...}`, with 1 to 6 hex digits, at most `10FFFF`; anything else after `\u` is an error. `\xHH`, with exactly two hex digits, keeps its meaning.
- A non-ASCII character written in a rule is read as UTF-8, and is one code point: `é` is U+00E9. Invalid UTF-8 in a rule is an error.
- Nothing is normalized, neither the rules nor the input: a decomposed `é` (`e` followed by U+0301) in a rule is two code points and does not match a precomposed `é`. Write `\u{E9}` when in doubt.
- `\u{D800}` to `\u{DFFF}` are single surrogates: `\u{D83D}\u{DE00}` is two characters, not U+1F600.
- `.` is any code point but `\n`: it matches U+2028, U+2029 and U+0085, which some languages count as line ends.

The generated lexer decodes its input into code points, according to the size of its code unit (`CharT`):

| String type | Read as | `é` | `中` | U+1F600 |
|---|---|---|---|---|
| `std::string`, `std::u8string` | UTF-8 | 2 positions | 3 positions | 4 positions |
| `std::u16string`, `std::wstring` on Windows | UTF-16 | 1 position | 1 position | 2 positions (surrogate pair) |
| `std::u32string`, `std::wstring` on Linux | not decoded | 1 position | 1 position | 1 position |

Each is one character for the rules, `get()` and `unget()`. `getMatchString()` and `getMatchLength()`, and the argument of `less(n)`, stay in positions (code units) of the input.

- **Invalid input is read, not rejected.** A lone UTF-16 surrogate is one character, its own value (U+D800 to U+DFFF), as a rule on `\u{D800}` names it. Each byte that does not belong to a valid UTF-8 sequence (truncated sequence, overlong form, encoded surrogate, value beyond U+10FFFF, stray continuation byte) is one character U+DC00 + byte, between U+DC80 and U+DCFF: valid input never gives these values, nothing is lost, and a U+FFFD in the text stays distinct from an error. `.` and the negated classes match them; to report invalid bytes as a lexeme, write a rule such as `[\u{DC80}-\u{DCFF}]+`.
- **The option `codeUnits`** reads one code unit per character, without decoding: for a `std::string` holding Latin-1 (a byte 0xE9 then matches a rule on `é`), or UCS-2. With it, a `std::string` lexer cannot match a code point above U+00FF.

  ```cpp
  ArithmeticLexer lexer(latin1Text, {.codeUnits = true});
  ```
- A 4-byte `CharT` is not checked: a value beyond U+10FFFF or a surrogate is read as is, and matches `.` and the negated classes but no other set (0xFFFFFFFF reads as the end of the input).
- A byte order mark (U+FEFF) is an ordinary character: the lexer does not skip it. Remove it before lexing, or write a rule for it.
- The generator does not know the string type the lexer will be used with: it does not warn about a rule that a type cannot match (a code point above U+00FF with `codeUnits` on a `std::string`).

#### Unicode properties

`\p{...}` matches the code points that have a Unicode property, `\P{...}` all the others (from 0 to 10FFFF). Language specifications define their identifiers this way:

```
\p{XID_Start}\p{XID_Continue}*            %name identifier
[\p{L}\p{Nl}_][\p{L}\p{Nl}\p{Mn}\p{Mc}\p{Nd}\p{Pc}\p{Cf}]*     %name csharpIdentifier
[\p{sc=Greek}\p{sc=Common}]+              %name greekText
```

| Syntax | Property |
|---|---|
| `\p{Lu}`, `\p{gc=Lu}`, `\p{General_Category=Uppercase_Letter}` | A General_Category value, or a grouping: `L`, `LC` (`Lu`, `Ll`, `Lt`), `M`, `N`, `P`, `S`, `Z`, `C` |
| `\p{sc=Greek}`, `\p{Script=Greek}` | Script |
| `\p{scx=Greek}`, `\p{Script_Extensions=Greek}` | Script_Extensions: the characters used with that script, even shared with others |
| `\p{Alphabetic}`, `\p{Uppercase}`, `\p{Lowercase}`, `\p{White_Space}`, `\p{Noncharacter_Code_Point}`, `\p{Default_Ignorable_Code_Point}`, `\p{ID_Start}`, `\p{ID_Continue}`, `\p{XID_Start}`, `\p{XID_Continue}` | Binary properties |
| `\p{Any}`, `\p{ASCII}`, `\p{Assigned}` | Every code point; U+0000 to U+007F; `\P{Cn}` |

- The data is that of **Unicode 18.0.0**. It is in the generator: a generated lexer holds only the sets its rules use, and keeps them whatever the version of the generator that is installed later.
- Names and values are those of `PropertyAliases.txt` and `PropertyValueAliases.txt` of the Unicode Character Database, with all their aliases. Case, spaces, `-` and `_` are ignored: `\p{Lu}`, `\p{uppercase letter}` and `\p{Uppercase_Letter}` are the same.
- In a description file (`.nl`), where a pattern ends at the first blank, a blank between the braces does not end it, as inside quotes or brackets: `\p{uppercase letter}+  %name upper`.
- Both forms can be used in macros, and inside brackets with other characters: `[\p{L}\p{Nd}_]`, `[^\p{L}]`.
- A script always needs its property: `\p{Greek}` is an error, since other tools disagree on its meaning (Script or Script_Extensions). Beware that `\p{sc}` alone is valid: it is the General_Category value `Sc` (Currency_Symbol).
- An unknown or unsupported property (`Block`, `Age`, ...), an unknown value, a value given to a binary property, and `\p` without braces are errors.
- The predefined classes stay ASCII: `\d` is `[0-9]`, not `\p{Nd}` (see [ADR 0004](docs/adr/0004-predefined-classes-stay-ascii.md)).
- Before a Unicode identifier rule, many keywords make a large automaton: [`%keywords_table`](#keywords-in-a-table-keywords_table) shortens the lexer.

Conformance to [UTS #18](https://www.unicode.org/reports/tr18/): RL1.2 (Properties), with the POSIX-compatible variant of RL1.2a (Compatibility Properties); RL1.3 (Subtraction and Intersection), where the operands are classes and a union after an operator must be bracketed (see [Set operations](#set-operations)). RL1.5 (Simple Loose Matches) is not claimed: [case-insensitive groups](#case-insensitive-groups) use the simple case folding, but never relate an ASCII character to a non-ASCII one.

The tables are in `NanoLexer/UnicodeData.cpp`, generated by a Python 3 script that downloads the Unicode Character Database, or reads it from a directory with `--ucd DIR`:

```bash
python tools/generateUnicodeData.py 18.0.0
```

---

## Future developments

- Additional unit tests and bug fixes
- Documentation
- GCC and Clang support
- Source code generation improvements
- Refactoring of legacy code
- Additional regular expression patterns

---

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
