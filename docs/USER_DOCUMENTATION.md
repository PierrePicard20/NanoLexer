# NanoLexer user documentation

NanoLexer generates a **lexer**, the part of a compiler or of an interpreter that cuts a text into words, numbers, operators and so on, from a set of regular expressions. The result is a single C++ header, without any dependency on NanoLexer.

There are two ways to describe a lexer:

- a **description file** (`.nl`), similar to a Lex file, given to the command-line tool `nanolex`;
- a small C++ program using the **library** (`NanoLexer::LexerGenerator`).

Both generate the same lexers and offer the same features. This documentation uses description files, which are easier to read; [chapter 9](#9-the-c-api) shows the C++ API and the equivalent of each directive.

The guide is meant to be read in order. The reference gives the complete lists and the exact rules.

**Guide**

1. [A first lexer](#1-a-first-lexer)
2. [The description file](#2-the-description-file)
3. [Writing expressions](#3-writing-expressions)
4. [Actions](#4-actions)
5. [Contexts: comments, strings, nesting](#5-contexts-comments-strings-nesting)
6. [Adjusting a lexeme from an action](#6-adjusting-a-lexeme-from-an-action)
7. [The input: Unicode, line ends, locations](#7-the-input-unicode-line-ends-locations)
8. [Keyword tables](#8-keyword-tables)
9. [The C++ API](#9-the-c-api)
10. [CMake integration](#10-cmake-integration)
11. [Complete examples](#11-complete-examples)

**Reference**

- [Command line and messages](#command-line-and-messages)
- [Directives of a description file](#directives-of-a-description-file)
- [Patterns](#patterns)
- [Unicode properties](#unicode-properties)
- [The generated lexer](#the-generated-lexer)
- [Exact rules](#exact-rules)

---

# Guide

## 1. A first lexer

Write the file `Words.nl`:

```lex
%%
[a-z]+      %name word
[0-9]+      %name number
"+"         %name plus
[ \t\n]+    %name blank
```

Each line after `%%` is a **rule**: a regular expression, then the name of the **lexeme** it recognizes. Generate the lexer:

```bash
nanolex Words.nl -o generated
```

This writes `generated/WordsLexer.h`, with the class template `NanoLexer::WordsLexer`. Use it in a program:

```cpp
#include "WordsLexer.h"
#include <iostream>
#include <string>

using Lexer = NanoLexer::WordsLexer<std::string>;

int main()
{
    std::string input = "abc + 42";
    Lexer lexer(input);
    for (Lexer::Lexeme l = lexer.lex(); l != Lexer::Lexeme::eof_; l = lexer.lex())
        std::cout << lexer.getLexemeName(l) << " \"" << lexer.getMatchString() << "\"\n";
}
```

```text
word "abc"
blank " "
plus "+"
blank " "
number "42"
```

- `lex()` reads the next lexeme and returns an element of the enum `Lexeme`: the name of the rule followed by `_`. At the end of the input, it returns `Lexeme::eof_`.
- Text that matches no rule gives `Lexeme::unknown_`. This is not a failure: the next call to `lex()` goes on after it.
- `getMatchString()` is the text of the current lexeme, as a `std::string_view` on the input.

> **The lexer reads the string in place, without copying it: the string must outlive the lexer.** `Lexer lexer("abc")`, with a temporary string, is a bug. To lex a file, read it entirely into a string first.

The generated header requires C++20 and nothing else.

## 2. The description file

A description file has three sections, separated by lines `%%`. Only the first two are required.

```lex
%name Calc
%{
#include <vector>
%}
Digit       [0-9]
Integer     {Digit}+
%%
{Integer}(\.{Integer})?     %name number
[a-z]+                      %name identifier
let
[ \t\n]+                    {}
%%
    int answer() const { return 42; }
```

**Definitions**, before the first `%%`:

- `%name Calc` names the lexer: the class is `CalcLexer`, in `CalcLexer.h`. Without it, the name is the one of the file.
- The text between `%{` and `%}` is copied before the class: include directives, types used by the actions.
- `Digit [0-9]` defines a **macro**, an expression that the rules and the next macros use as `{Digit}`. A macro is always taken as a whole: if `M` is `a|b`, `x{M}` is `x(a|b)`. The name of a macro is an identifier: letters, digits and `_`, not starting with a digit.
- Other directives turn options on. They are presented along this guide, and listed in the [reference](#directives-of-a-description-file).

**Rules**, between the two `%%`. A rule is a pattern, then optional commands (`%name`, `%push`, `%pop`), then an optional action between braces:

- **The pattern starts at the first column and ends at the first blank.** A blank that belongs to the pattern must be between quotes or brackets, or escaped: `"end if"`, `[ ]`, `end\ if`.
- The `{` of an action is on the line of its rule; the action may then span several lines.
- An empty action `{}` **ignores** the lexeme: `lex()` goes on to the next one without returning.

**User code**, after the second `%%`, is copied at the end of the class, in a public section.

There is no syntax for comments outside of the C++ code. A line starting with a blank is an error in the first two sections, unless it is inside a block.

### Which rule wins

At each point of the input, the lexer chooses:

1. the rule with the **longest** match;
2. at equal length, the **first** rule of the file.

In the example, `let` comes after `identifier`, which matches the same text: the rule `let` can never win. `nanolex` notices it:

```text
Calc.nl(10): warning: rule 'let' is removed from the automaton: it is never accepted, the rule 'identifier' before it matches all its texts
```

Write the keywords **before** the identifiers. `let` then gives the lexeme `let_`, while `letter` is still an identifier, as its match is longer.

### Names of lexemes

`%name word` gives `Lexeme::word_`. Without `%name`, a pattern made only of letters is its own name (`let` gives `let_`), and any other rule gets a generated name `_lexeme_N`. Name every rule whose lexeme your program tests.

## 3. Writing expressions

The essentials:

| Pattern | Matches |
|---|---|
| `abc` | the text `abc` |
| `[a-z_]` | one letter from `a` to `z`, or `_` |
| `[^a-z]` | one character that is not such a letter, line ends included |
| `.` | any character but `\n` |
| `a*`, `a+`, `a?` | zero or more, one or more, zero or one `a` |
| `a{3}`, `a{2,}`, `a{2,5}` | exactly 3, at least 2, 2 to 5 `a` |
| `ab\|cd` | `ab` or `cd` |
| `(ab)+` | one or more `ab` |
| `\d`, `\w`, `\s` | a digit, a word character `[0-9A-Za-z_]`, a space: ASCII only |
| `\n`, `\t`, `\x41`, `\u{4E2D}` | a character given by an escape |

The complete list is in the [reference](#patterns).

### Special characters

These characters have a meaning, or are reserved, and must be escaped with `\` or quoted to stand for themselves:

```text
. * + ? | ( ) [ ] { } ^ / \ " - ,
```

Note that `-` and `,` are among them, even outside brackets. **Inside brackets, the same characters must be escaped**, except `/` and `"`: write `[\+\-\*/]`, not `[+*/-]`. Otherwise, `nanolex` reports a syntax error.

The simplest way to write a fixed text is between quotes, where only `"` and `\` are special:

```lex
%%
"+="            %name add_assign
"(*"            %name open
"\\d"           %name backslash_d
[\+\-\*/]       %name operator
```

The rule `backslash_d` matches the two characters `\d`.

### Set operations

A class may contain other classes, and two operators combine them: the difference `--` and the intersection `&&`.

```lex
%%
[[a-z]--[aeiou]]+       %name consonants
[aeiou]+                %name vowels
[\p{L}--\p{ASCII}]+     %name non_ascii_letters
```

On `strong`, the lexemes are `consonants "str"`, `vowels "o"`, `consonants "ng"`.

Each operand is a class of its own, hence the inner brackets: `[a-z--aeiou]` is an error, whose message says how to write it. See the [exact rules](#set-operations-1).

### Ignoring case

`(?i:r)` matches `r` whatever its case. Only the inside of the group is affected:

```lex
%%
(?i:select)             %name select
(?i:from)               %name from
0(?i:x[0-9a-f]+)        %name hex
[a-zA-Z]+               %name identifier
```

`SELECT`, `Select` and `select` all give `select_`. In `0XfF`, the `x` and the digits may be in any case.

### Looking at what follows: `r/s`

`r/s` matches `r` only if `s` follows. `s` is not part of the lexeme, and is read again by the next one:

```lex
%%
[0-9]+/\.\.         %name bound
[0-9]+\.[0-9]*      %name number
[0-9]+              %name integer
\.\.                %name dots
```

On `1..2`, the lexemes are `bound "1"`, `dots ".."`, `integer "2"`. On `1.5`, the only lexeme is `number "1.5"`. Without the first rule, `1..2` would give the number `1.`.

`r` or `s` must have a fixed length: `a+/bc` and `ab/c+` are valid, `a+/b+` is an error.

### Beginning and end of line: `^r` and `r$`

`^` at the start of a rule asks for the beginning of a line, `$` at its end for the end of a line:

```lex
%%
^"#"[a-z]+          %name directive
"//".*$             %name comment
[a-z#]+             %name text
[ \n]               %name blank
```

On `#if #if`, the lexemes are `directive "#if"`, `blank " "`, `text "#if"`. The line end is never part of the lexeme of `r$`: it is read again. The beginning and the end of the input count as the beginning and the end of a line.

Both apply to the whole rule: `^a|b` is `^(a|b)`. To match the characters themselves, write `"^"` or `\^`, `"$"` or `\$`.

## 4. Actions

An action is C++ code run when its rule matches. In the action, the functions of the lexer are called without prefix: `getMatchString()`, `getMatchLength()` (the length of the lexeme) and `getAcceptedLexeme()` (its `Lexeme`).

- An action that **returns** a value makes `lex()` return it.
- An action that does not return makes the lexeme **ignored**: `lex()` goes on to the next one.

```lex
%%
[a-z]+      %name word      { if (getMatchLength() > 3) return getAcceptedLexeme(); }
[ \n]+                      {}
```

On `the quick fox`, the only lexeme is `word "quick"`.

A rule without action runs the **default action**, which returns the lexeme. `%default` replaces it. It does not apply to unknown text nor to the end of the input.

### Returning your own tokens

By default, `lex()` returns a `Lexeme`. `%type` chooses another type, typically a structure with the value of the token:

```lex
%{
struct Token
{
    enum Kind { number, op, end, error } kind;
    int value = 0;
    char op_ = 0;
};
%}
%%
%type Token
[0-9]+          { return Token{ Token::number, std::stoi(std::string(getMatchString())) }; }
[\+\-\*/]       { return Token{ Token::op, 0, getMatchString()[0] }; }
[ \t\n]+
<<EOF>>         { return Token{ Token::end }; }
<<UNKNOWN>>     { return Token{ Token::error }; }
```

`%type` is written in the rules section. With it:

- **`<<EOF>>`**, the action of the end of the input, is **required**: NanoLexer cannot invent a value of your type.
- **`<<UNKNOWN>>`** is the action of the text that matches no rule. Without it, unknown text is ignored.
- the default action does nothing: a rule without action, as the blanks here, is ignored.

`<<EOF>>` and `<<UNKNOWN>>` may also be used without `%type`. The action of `<<EOF>>` should always return: otherwise `lex()` never ends.

### Keeping data between lexemes

Declare the data modified by the actions in a `%state` block. The actions use it without prefix; the user code section reaches it through `current`:

```lex
%state {
    int depth = 0;
}
%%
"("         %name open      { depth++; return getAcceptedLexeme(); }
")"         %name close     { depth--; return getAcceptedLexeme(); }
[a-z ]+     %name text
%%
    int getDepth() const { return current.depth; }
```

The caller reads `lexer.getDepth()` after each lexeme. A `%state` block may also contain functions, useful to share code between actions.

Prefer `%state` to fields in the user code section. The lexer copies this state each time it accepts a match, and restores it when it goes back to that match: the data stays consistent with the lexemes. Keep it small and copyable for the same reason.

### Unknown text

By default, all that the lexer read before giving up is one unknown lexeme: with the only rule `"<!--"`, `<!x` is unknown up to the `x`. `%recovery char` makes each unknown lexeme one character long, and lexing starts again at the next character:

```lex
%recovery char
%%
"<!--"      %name open_comment
[a-z!]+     %name text
```

On `<!x`, the lexemes are unknown `<`, then `text "!x"`. With the default recovery, the only lexeme is unknown `<!x`.

## 5. Contexts: comments, strings, nesting

A regular expression cannot describe everything in a comment or a string comfortably, and nothing nested at all. A **context** is another set of rules, used for a part of the text:

```lex
%%
"/*"        %push Comment   %name comment
[a-z]+                      %name word
[ \n]+                      {}

%context Comment
"*/"        %pop
[^\*]+
\*
```

- `%push Comment` on a rule: once it matches, the rules of the context `Comment` apply.
- `%pop` on a rule of the context: back to the previous context.
- **Everything read from the push to the pop is one lexeme**, the one of the rule that pushed. On `a /* b */ c`, the lexemes are `word "a"`, `comment "/* b */"`, `word "c"`. The rules of a pushed context give no lexeme: they only say what the text may contain.
- The action of the pushing rule runs after the pop: `getMatchString()` is the whole comment.

The rules before the first `%context` are those of the **main context**. In a pushed context too, the longest match wins, then the first rule.

### Nested constructs

A context may push another one, or itself. This one reads nested comments:

```lex
%%
"/*"        %push Comment   %name comment
[a-z ]+                     %name text

%context Comment
"*/"        %pop
"/*"        %push Comment
[^\*/]+
[\*/]
```

`/* a /* b */ c */` is a single lexeme.

### Strings, and text that is not closed

```lex
%%
\"          %push String    %name text
[a-z]+                      %name word

%context String
\"          %pop
[^"\\\n]+
\\[nt"\\]
```

The context accepts ordinary characters and four escapes. On anything else (a line end, `\q`, the end of the input), no rule matches: the context **fails**, and so does the rule that pushed it. The text is then unknown, unless a shorter match was possible.

To run code when a context fails, for example to remember the reason, write a `<<UNKNOWN>>` action in its section. It does not prevent the failure.

### Actions of a pushed context

The rules of a pushed context may have actions, to update the `%state` data: count the lines, remember that an escape was seen. They run as soon as their rule matches, and have some limits:

- they cannot return a value from `lex()`: `nanolex` warns about a `return`;
- `getMatchString()` starts at the beginning of the **whole lexeme**, not of the match of the rule, and may already include the character after the match. Do not use it to collect pieces of text: decode the whole lexeme in the action of the pushing rule, or in your program, as the [JSON example](../example/json) does.
- the functions of the next chapter are not available there.

## 6. Adjusting a lexeme from an action

Four functions let an action of the main context change its lexeme, when a regular expression is not enough.

### Giving the end back: `less`

`less(n)` keeps the first `n` positions of the lexeme and gives the rest back to the input, as `yyless` in Lex:

```lex
%%
[a-z]+"()"      %name call      { less(getMatchLength() - 2); return getAcceptedLexeme(); }
[a-z]+          %name word
"("|")"         %name paren
```

On `f()`, the lexemes are `call "f"`, `paren "("`, `paren ")"`.

### Reading further: `get` and `unget`

`get()` reads the next character and adds it to the lexeme; it returns `eof` at the end of the input. `unget()` gives the last character back. This rule reads a raw text, delimited by as many `=` on both sides, as `[==[ ... ]==]` in Lua:

```lex
%%
"["=*"["        %name long_text {
                    const int openLength = getMatchLength();
                    const std::string close = "]" + std::string(openLength - 2, '=') + "]";
                    while (get() != eof)
                        if (getMatchLength() >= openLength + (int)close.size() && getMatchString().ends_with(close))
                            return getAcceptedLexeme();
                    less(openLength);   // not closed: the lexeme is the opening only
                    return getAcceptedLexeme();
                }
[a-z]+          %name word
[ \]=]+         {}
```

On `[=[a]]b]=] c`, the lexemes are `long_text "[=[a]]b]=]"` and `word "c"`.

> Do not call `unget()` after a `get()` that returned `eof`: nothing was read, so a real character would be given back.

### Reporting another lexeme: `accept`

An action may find out that the text is something else than what its rule says. `%lexeme` declares a lexeme without rule, and `accept` reports it:

```lex
%lexeme keyword
%%
[a-z]+      %name word      {
                                if (getMatchString() == "begin" || getMatchString() == "end")
                                    accept(Lexeme::keyword_);
                                return getAcceptedLexeme();
                            }
[ \n]+                      {}
```

On `begin x`, the lexemes are `keyword "begin"`, `word "x"`. `accept` also takes the lexeme of another rule, or `Lexeme::unknown_`. It does not return from the action: `return getAcceptedLexeme();` is still needed.

The [JavaScript example](../example/javascript) combines all of them to tell a division from a regular expression.

> **Never leave a lexeme empty** (`less(0)`, or too many `unget()`): `lex()` would match the same text forever. An `assert` reports it in Debug.

## 7. The input: Unicode, line ends, locations

### Unicode

The rules describe **characters**, that is Unicode code points, and the description file is in UTF-8:

```lex
%%
\p{XID_Start}\p{XID_Continue}*      %name identifier
[0-9]+                              %name number
"→"|"≤"                             %name symbol
\u{1F600}                           %name grinning
[ \n]+                              {}
```

`\p{...}` is the set of the characters with a Unicode property: `\p{XID_Start}` and `\p{XID_Continue}` are the usual definition of identifiers, `\p{L}` the letters, `\p{sc=Greek}` the Greek script (see the [list](#unicode-properties)). `\P{...}` is the complement.

The lexer decodes its input according to the type of string given to the class template:

| String type | Input |
|---|---|
| `std::string`, `std::u8string` | UTF-8 |
| `std::u16string`, and `std::wstring` on Windows | UTF-16 |
| `std::u32string`, and `std::wstring` on Linux | one code point per element |

Lengths (`getMatchLength()`, `less(n)`) are counted in **positions**, the elements of the string, while `get()` and `unget()` move by characters: in UTF-8, `é` is one character of two positions.

For a `std::string` in Latin-1, turn decoding off with an option of the constructor; each byte is then one character:

```cpp
Lexer lexer(latin1Text, { .codeUnits = true });
```

Good to know:

- `\d`, `\w`, `\s` and `[:alpha:]` are **ASCII only**: programming languages usually want `[0-9]` for a number. Write `\p{Nd}`, `\p{L}`... for the whole of Unicode.
- Nothing is normalized: `é` written as `e` and a combining accent is two characters.
- A byte order mark is an ordinary character: remove it before lexing, or write a rule for it.

### Line ends

By default, `\n` is the only line end. On a Windows text, `.` therefore matches the `\r` of `\r\n`, and `"//".*` keeps it at the end of the comment. The option `lineEnds` of the constructor makes the lexer read other line ends as a single `\n`:

```cpp
Lexer lexer(input, { .lineEnds = Lexer::LineEnds::Ascii });
```

| Value | Read as `\n`, besides `\n` itself |
|---|---|
| `None` (default) | nothing |
| `Ascii` | `\r\n`, and `\r` alone: Python, C, Rust |
| `EcmaScript` | the same, LS and PS (U+2028, U+2029): JavaScript |
| `CSharp` | the same, and NEL (U+0085) |
| `Uts18` | the same, VT and FF: Unicode Technical Standard #18 |

`.`, `\n`, `[^\n]`, `^` and `$` then agree on what a line end is. The text is not modified: `getMatchString()` still contains the original characters. The choice belongs to each lexer object: the lexer is not generated again.

> **Warning: with this option, a pattern that names the original characters never matches them.** With `Ascii`, the lexer reads `\r\n` as a single `\n`, so **the pattern `\r\n` never matches the text `\r\n`**. There is no error and no warning: the text goes to another rule, or is unknown. The match string is misleading here, as it does contain `\r\n`.
>
> | Pattern | Matches the text `\r\n` without the option | with `Ascii` |
> |---|---|---|
> | `\r\n` | yes | **never** |
> | `\n` | no, only its `\n` | yes |
> | `\n\|(\r\n)` | yes | yes |
>
> Before using the option, look for `\r`, `\v`, `\f`, `\u{85}`, `\u{2028}` and `\u{2029}` in the rules, and write line ends as `\n`, or as `\n|(\r\n)` if the lexer must work with and without the option.

Bits can be chosen one by one: see [Options](#constructors-and-options).

### Lines and columns

`%locations` gives the line and the column of each lexeme:

```lex
%locations
%%
[a-z]+      %name word
[ \t\n]+    {}
```

```cpp
std::string input = "ab cd\n  ef";
Lexer lexer(input);
while (lexer.lex() != Lexer::Lexeme::eof_)
{
    Lexer::Location begin = lexer.getBeginLocation(), end = lexer.getEndLocation();
    std::cout << lexer.getMatchString() << " " << begin.line << ":" << begin.column
              << "-" << end.line << ":" << end.column << "\n";
}
```

```text
ab 1:1-1:3
cd 1:4-1:6
ef 2:3-2:5
```

Lines and columns start at 1. The end is just after the last character. A column counts characters: a tab is one, and so is an accented letter.

When the text is a fragment of a larger one, give its start location to the constructor: `Lexer lexer(input, { 12, 9 });` starts at line 12, column 9.

The option has a cost, as each lexeme is read a second time to count its lines: that is why it is off by default.

## 8. Keyword tables

A language with many keywords makes a large lexer, as each keyword adds states to the automaton. With `%keywords_table`, the lexer matches the identifier rule, then looks the text up in a table of keywords:

```lex
%keywords_table
%%
if
while
(?i:select)
[a-zA-Z_][a-zA-Z_0-9]*      %name identifier
[ \t\n]+                    {}
```

Nothing else changes: same lexemes, same actions, only a smaller header. It is worth it from a few dozen keywords, above all with a Unicode identifier rule.

Keywords are still written before the identifiers. When a keyword cannot go in a table, `nanolex` says why with an `info` message, and the lexer is correct anyway. See the [exact conditions](#keyword-tables).

## 9. The C++ API

Instead of `nanolex`, a program can describe the lexer with the class `NanoLexer::LexerGenerator`. This is useful to compute the rules (from a list of keywords, for example), or to avoid another tool in a build.

```cpp
#include <NanoLexer.h>
#include <iostream>

int main()
{
    try
    {
        NanoLexer::LexerGenerator gen("Words");             // generates WordsLexer.h

        gen.addMacro("[0-9]", "Digit");

        gen.addExpression("{Digit}+(\\.{Digit}+)?", "number");
        for (const char* keyword : { "if", "else", "while" })
            gen.addExpression(keyword);                     // Lexeme::if_, else_, while_
        gen.addExpression("[a-z]+", "word");
        gen.addVerbatimExpression("+", "plus");             // the text "+": nothing to escape
        gen.addExpression("[ \\t\\n]+", "blank")->addOnMatchCode("");   // ignored

        gen.addExpression("\"/*\"", "comment")->setPushContext("Comment");
        gen.newContext("Comment");                          // the next rules belong to this context
        gen.addExpression("\"*/\"")->setPopAction();
        gen.addExpression("[^\\*]+");
        gen.addExpression("\\*");

        gen.generateLexer();
        for (const auto& warning : gen.getWarnings())
            std::cerr << "warning: " << warning.ruleName << ": " << warning.message << "\n";
        gen.generateFiles("cpp", "generated");
    }
    catch (const NanoLexer::NanoLexerException& e)
    {
        for (const auto& message : e.getMessages())
            std::cerr << "error: " << message << "\n";
        return 1;
    }
}
```

- The expressions are those of the description files, in C++ string literals: **a `\` is written `\\`**, unless you use a raw literal such as `R"(\d+)"`.
- `addVerbatimExpression` has no equivalent in a description file, where quotes play this role.
- `generateLexer()` builds the lexer, and can be called only once. `generateFiles(language, directory)` then writes the header. `"cpp"` is the only language today.
- Errors are reported by `NanoLexerException`, which holds one or more messages.

Two things to know about `generateFiles`:

- it reads a skeleton in a directory `lexer_sk` **next to the running program**. Copy it there, as shown in [chapter 10](#with-the-library);
- a relative output directory starts from the directory **of the program**, not from the current one.

### Equivalences

The methods written with `->` are called on the rule returned by `addExpression`, as in `gen.addExpression("a+")->setPopAction()`; the others are called on the generator.

| Description file | C++ API |
|---|---|
| `%name Calc` (definitions) | `LexerGenerator("Calc")` |
| `Digit [0-9]` | `addMacro("[0-9]", "Digit")` |
| `%{ ... %}` | `addPrologue(code)` |
| `%state { ... }` | `addStateMembers(code)` |
| `%lexeme name` | `declareLexeme("name")` |
| `%recovery char` | `setUnknownRecovery(LexerGenerator::UnknownRecovery::SkipOneChar)` |
| `%keywords_table` | `setKeywordsTable(true)` |
| `%locations` | `setLocations(true)` |
| `pattern %name word` | `addExpression("pattern", "word")` |
| `%push Comment`, `%pop` | `->setPushContext("Comment")`, `->setPopAction()` |
| `{ action }` on a rule | `->addOnMatchCode("action")` |
| `%context Comment` | `newContext("Comment")` |
| `%type Token` | `setReturnType("Token")` |
| `%default { ... }` | `addDefaultMainContextOnMatch(code)` |
| `<<EOF>> { ... }` | `addOnEof(code)` |
| `<<UNKNOWN>> { ... }` in the main context | `addOnUnknown(code)` |
| `<<UNKNOWN>> { ... }` in a `%context` | `addOnCurrentContextFailure(code)` |
| user code section | `addMembers(code)` |

`addOnEof` and `addOnUnknown` must be called before the first `newContext`. Except for `addMacro`, `addExpression`, `addVerbatimExpression` and `declareLexeme`, call each method once: a second call does not add to the first one.

Some methods exist only in the library:

| Method | Role |
|---|---|
| `addOnCreate(code)` | code run by the constructor of the generated lexer, as a member of its state |
| `addOnStartLex(code)` | code run before each lexeme is matched, ignored ones included |
| `addPublicMembers`, `addProtectedMembers`, `addPrivateMembers` | members added to the class, by access |
| `getWarnings()`, `getInfos()` | the messages of `generateLexer()` on the rules |
| `getDebugString()` | a description of the automaton, for tests |

The comments of [`NanoLexer.h`](../include/NanoLexer.h) describe every method.

## 10. CMake integration

Once NanoLexer is [installed](../README.md#installation), `find_package(NanoLexer)` finds it. Add `-DCMAKE_PREFIX_PATH=<install directory>` if it is not in a standard place.

### With `nanolex`

Generate the header in the build directory each time the description file changes:

```cmake
find_package(NanoLexer REQUIRED)

set(generated ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_custom_command(
    OUTPUT ${generated}/WordsLexer.h
    COMMAND NanoLexer::nanolex ${CMAKE_CURRENT_SOURCE_DIR}/Words.nl -o ${generated}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Words.nl
    VERBATIM
)

add_executable(my_program main.cpp ${generated}/WordsLexer.h)
target_include_directories(my_program PRIVATE ${generated})
target_compile_features(my_program PRIVATE cxx_std_20)
```

`my_program` is not linked with NanoLexer: it only includes the generated header. You may also commit the generated header, and do without NanoLexer in the build.

### With the library

Link the generator program with `NanoLexer::NanoLexer`, and copy the skeleton next to it:

```cmake
add_executable(generate_lexer generator.cpp)
target_link_libraries(generate_lexer PRIVATE NanoLexer::NanoLexer)
target_compile_features(generate_lexer PRIVATE cxx_std_20)
add_custom_command(TARGET generate_lexer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${NanoLexer_LEXER_SK_DIR}" "$<TARGET_FILE_DIR:generate_lexer>/lexer_sk")
```

With MSVC, build the generator in the same configuration (Release or Debug) as the installed library.

## 11. Complete examples

The directory [`example/`](../example) is a CMake project with four programs, ready to build:

| Example | What it does | Shows |
|---|---|---|
| [`arithmetic`](../example/arithmetic) | a calculator | the C++ API, macros, verbatim expressions, ignored lexemes, a parser on top of the lexer |
| [`json`](../example/json) | checks a JSON file and prints an outline | `%type`, `<<EOF>>`, `<<UNKNOWN>>`, a context for the strings, errors with line and column |
| [`sql`](../example/sql) | rewrites a query with its keywords in upper case | case-insensitive keywords, `%keywords_table`, Unicode identifiers, nested comments |
| [`javascript`](../example/javascript) | lists the lexemes of a JavaScript file | `%state`, `%default`, `%lexeme`, `accept`, `get`, `unget`, `less`, nested contexts, line ends, locations |

---

# Reference

## Command line and messages

```text
nanolex <file.nl> [-o <output directory>] [-l <language>] [-Werror]
```

| Option | Meaning |
|---|---|
| `-o <directory>` | where to write `<name>Lexer.h`; created if needed; the current directory by default |
| `-l <language>` | the skeleton to use, a directory of `lexer_sk`: `cpp`, the default and the only one |
| `-Werror` | with any warning, write no file and exit with 1 |

Messages are written to the standard error output as `file.nl(line): message`, which Visual Studio recognizes, or `file.nl: message` without a line.

| Kind | Effect |
|---|---|
| error | no file is written, the exit code is 1 |
| `warning:` | the lexer is generated, unless `-Werror` is given |
| `info:` | the lexer is generated, even with `-Werror` |

The exit code is 0 on success, and 2 when the command line is wrong. There are three warnings:

- a rule is never accepted, because rules before it match all its texts (see [Hidden rules](#hidden-rules));
- an action of a pushed context contains `return`;
- some code uses a name starting with `_nl_`, reserved for the internals of the generated lexer.

An information message tells why a keyword is not in a [keyword table](#keyword-tables).

## Directives of a description file

Definitions section:

| Directive | Meaning |
|---|---|
| `%name Name` | name of the lexer; the base name of the file by default |
| `%{` ... `%}` | C++ code copied before the class, outside its namespace; each delimiter alone on its line; several blocks allowed |
| `Name pattern` | a macro |
| `%state { ... }` | members of the lexer state; several blocks allowed |
| `%lexeme name ...` | declares one or more lexemes without rule; several lines allowed |
| `%recovery attempt` or `char` | how much unknown text is skipped (`attempt` by default) |
| `%keywords_table` | recognizes the keywords with tables |
| `%locations` | gives the line and column of the lexemes |

Rules section:

| Line | Meaning |
|---|---|
| `pattern commands { action }` | a rule; the commands and the action are optional |
| `%type Type` | return type of `lex()` |
| `%default { ... }` | action of the main-context rules without action |
| `<<EOF>> { ... }` | action of the end of the input; main context only |
| `<<UNKNOWN>> { ... }` | action of unknown text, or of the failure of a `%context`; one per context |
| `%context Name` | the next rules belong to the context `Name` |

Commands of a rule, in any order, each at most once:

| Command | Meaning |
|---|---|
| `%name name` | name of the lexeme; main context only |
| `%push Name` | pushes a context; not with `%pop` |
| `%pop` | pops the context; only in a `%context`, which needs at least one |

- The name of a lexeme is an identifier, unique, other than `eof` and `unknown`, and does not start with `_lexeme_`.
- Without `%name`, a pattern made only of letters is its own name, and so is a group of such letters, as written: `(?i:select)` gives `select_`. `select` and `(?i:select)` in the same context need a `%name` for one of them.

## Patterns

| Pattern | Matches |
|---|---|
| `x` | the character `x`, if it is not [special](#special-characters) |
| `.` | any character but `\n` |
| `[xyz]` | `x`, `y` or `z` |
| `[abj-oZ]` | `a`, `b`, a letter from `j` to `o`, or `Z` |
| `[^A-Z\n]` | any character but an upper-case letter or `\n` |
| `[[a-z][0-9]_]` | nested classes: the same as `[a-z0-9_]` |
| `[A--B]`, `[A&&B]` | the characters of the class `A` not in the class `B`; those in both |
| `r*`, `r+`, `r?` | zero or more, one or more, zero or one `r` |
| `r{4}`, `r{2,}`, `r{2,5}` | exactly 4, at least 2, 2 to 5 `r` |
| `rs` | `r` followed by `s` |
| `r\|s` | `r` or `s` |
| `(r)` | `r` |
| `(?i:r)` | `r`, without regard to case |
| `{name}` | the macro `name` |
| `"text"` | the text, where only `"` and `\` are special |
| `r/s` | `r`, only when followed by `s` |
| `^r`, `r$` | `r`, only at the beginning, at the end of a line |
| `\a \b \f \n \r \t \v` | the ANSI C escapes |
| `\0`, `\12`, `\267` | 1 to 3 octal digits, as many as possible, at most `\377` |
| `\x3d` | exactly two hexadecimal digits |
| `\u{4E2D}`, `\x{4E2D}` | a code point: 1 to 6 hexadecimal digits, at most `10FFFF` |
| `\d`, `\D` | a digit `[0-9]`; any other character |
| `\w`, `\W` | a word character `[0-9A-Za-z_]`; any other character |
| `\s`, `\S` | a space `[\t\n\v\f\r ]`; any other character |
| `\p{...}`, `\P{...}` | a character with a [Unicode property](#unicode-properties); any other character |
| `\X` | for any other character `X`: `X` itself |

POSIX classes, all ASCII, used alone or inside brackets (`[:digit:]`, `[[:digit:]_]`):

| Class | Characters |
|---|---|
| `[:alpha:]`, `[:lower:]`, `[:upper:]` | letters; lower-case letters; upper-case letters |
| `[:digit:]`, `[:xdigit:]` | digits; hexadecimal digits |
| `[:alnum:]` | letters and digits |
| `[:blank:]`, `[:space:]` | space and tab; the same as `\s` |
| `[:punct:]` | punctuation |
| `[:graph:]`, `[:print:]` | `[:alnum:]` and `[:punct:]`; the same and the space |
| `[:cntrl:]` | control characters, U+0000 to U+001F and U+007F |

**Precedence**, from the tightest to the loosest: the postfix operators (`*`, `+`, `?`, `{...}`), concatenation, `|`, then `/` and the final `$`, then the initial `^`. So `ab|cd` is `(ab)|(cd)`, and `ab*` is `a(b*)`.

**Empty match**: a match is never empty. The rule `x*` needs at least one `x`.

**Quoted text**: the character escapes keep their meaning between quotes; the class escapes (`\d`, `\p{...}`) are an error there. A postfix operator after the quotes applies to the last character only: `"ab"*` is `ab*`. Write `("ab")*` to repeat the text.

### Set operations

- **An operand is a class**: bracketed, predefined or Unicode property. A character or an interval is not one: write `[\w--[_]]`, not `[\w--_]`.
- The two operators have the same precedence and apply from left to right: `[A--B&&C]` is `[[A--B]&&C]`.
- Several classes may come before the first operator, and form its left operand: `[\p{L}\p{Nd}--[aeiou]]`. Only another operator may follow a right operand: `[\p{L}--\p{Lu}\p{Nd}]` has two readings and is an error. Write `[[\p{L}--\p{Lu}]\p{Nd}]` or `[\p{L}--[\p{Lu}\p{Nd}]]`.
- `^` applies to the result: `[^A--B]` is any character out of `[A--B]`.
- An empty result is accepted: the rule never matches.
- A blank inside the brackets is a character. Write `\-` and `\&` for the characters `-` and `&&`; a single `&` is ordinary.

### Case-insensitive groups

- Each character and each interval written in the group also matches its case equivalents, before any complement or set operation: `(?i:[^a])` is `[^aA]`.
- The predefined classes and `\p{...}` are unchanged: `(?i:\p{Lu})` is `\p{Lu}`.
- A macro used in the group is case-insensitive there, and only there.
- The equivalences are those of the simple case folding of Unicode, but **an ASCII character is never equivalent to another one**: `(?i:é)` matches `É`, and `(?i:s)` does not match `ſ` (U+017F), so that no odd spelling of a keyword is accepted.
- One character matches one character: `(?i:ß)` does not match `SS`.
- `^`, `/` and the final `$` stay outside the group: `^(?i:rem)`. The forms `(?i)`, `(?-i:r)` and `(?:r)` do not exist.

### Trailing context and anchors

- `/` appears at most once in a rule, neither in parentheses nor in a macro. It cannot be combined with `$`.
- `r` must not match the empty text in `r/s` and `r$`.
- To compare the lengths of the matches, `s` counts, as does the line end of `r$`: `[a-z]+$` wins over `[a-z]+` at the end of a line, whatever their order. The end of the input counts as one character there.
- `$` is an anchor only as the last character of a rule, and an ordinary character elsewhere. An unescaped `^` elsewhere than at the start of a rule or of a class is an error.
- In a pushed context, `^` and `$` concern the match of the rule, not the whole lexeme: `^"*"` finds the stars at the beginning of the lines of a comment. A rule `r$` that pushes a context fails at the end of the input, as the context has nothing to read.
- To end a `//` comment, prefer the single rule `"//".*$` to a context popped by `[^\n]+$`: the latter needs at least one character, and fails on an empty comment.

## Unicode properties

| Syntax | Property |
|---|---|
| `\p{Lu}`, `\p{gc=Lu}`, `\p{General_Category=Uppercase_Letter}` | General_Category: a value, or a grouping `L`, `LC`, `M`, `N`, `P`, `S`, `Z`, `C` |
| `\p{sc=Greek}`, `\p{Script=Greek}` | Script |
| `\p{scx=Greek}`, `\p{Script_Extensions=Greek}` | Script_Extensions: the characters used with that script, even shared with others |
| `\p{Alphabetic}`, `\p{Uppercase}`, `\p{Lowercase}`, `\p{White_Space}`, `\p{Noncharacter_Code_Point}`, `\p{Default_Ignorable_Code_Point}`, `\p{ID_Start}`, `\p{ID_Continue}`, `\p{XID_Start}`, `\p{XID_Continue}` | binary properties |
| `\p{Any}`, `\p{ASCII}`, `\p{Assigned}` | every code point; U+0000 to U+007F; `\P{Cn}` |

- The data is the one of **Unicode 18.0.0**. A generated lexer contains the sets its rules use, and keeps them.
- Names and values are those of the Unicode Character Database, aliases included. Case, spaces, `-` and `_` are ignored: `\p{uppercase letter}` is `\p{Uppercase_Letter}`.
- A script needs its property: `\p{Greek}` is an error. Beware that `\p{sc}` alone is the category `Sc`, the currency symbols.
- Other properties (`Block`, `Age`...) are not supported, and reported as errors.

Conformance to [UTS #18](https://www.unicode.org/reports/tr18/):

- RL1.2 (Properties), with the POSIX-compatible variant of RL1.2a (Compatibility Properties).
- RL1.3 (Subtraction and Intersection), where the operands are classes and a union after an operator must be bracketed.
- RL1.5 (Simple Loose Matches) is not claimed, as case-insensitive groups never relate an ASCII character to another one.

## The generated lexer

`NanoLexer::<Name>Lexer<String>` is a class template on a `std::basic_string` type, whose elements are 1, 2 or 4 bytes long. A lexer cannot be copied.

| Member | Role |
|---|---|
| `enum class Lexeme` | `unknown_`, `eof_`, the lexemes of the main-context rules in their order, then the declared lexemes |
| `lex()` | reads the next lexeme; returns a `Lexeme`, or the type given by `%type` |
| `getMatchString()` | text of the current lexeme, valid as long as the input string |
| `getMatchLength()` | its length, in positions |
| `getAcceptedLexeme()` | its `Lexeme`, also with `%type` |
| `getLexemeName(l)` | the name of a lexeme, without the `_`: `"word"` |
| `getLexemeExpression(l)` | the expression of its rule; `<DECLARED>` for a declared lexeme |
| `getBeginLocation()`, `getEndLocation()` | with `%locations`: a `Location { line, column }` |
| `eof` | the value -1, returned by `get()` at the end of the input |

These functions describe the current lexeme until the next call to `lex()`.

Names starting with `_nl_` are internal. In the actions and in `%state` code, the members of the lexer hide some names of the standard library, even after `using namespace std;`: write `std::get<0>(t)` and `std::less`. A `%state` member cannot be named `get`, `unget`, `less` or `accept`.

### Constructors and options

```cpp
Lexer lexer(input);
Lexer lexer(input, { .lineEnds = Lexer::LineEnds::Ascii, .codeUnits = false });
Lexer lexer(input, { 12, 9 });                                          // with %locations
Lexer lexer(input, { .lineEnds = Lexer::LineEnds::Ascii }, { 12, 9 });  // with %locations
```

`lineEnds` is a mask; its bits combine with `|`:

| Bit | Read as `\n` |
|---|---|
| `CrLf` | `\r\n`, one character of two positions |
| `Cr` | a `\r` not followed by `\n` |
| `Nel` | U+0085 |
| `LsPs` | U+2028 and U+2029 |
| `VtFf` | U+000B and U+000C |

- With `Cr` but not `CrLf`, the `\r` of `\r\n` is an ordinary character. Use `Ascii` instead.
- With `CrLf` but not `Cr`, the only text that the pattern `\r\n` still matches is `\r\r\n`.
- NEL, LS and PS are recognized as decoded characters. With `codeUnits` on a `std::string`, the byte `0x85` is NEL: beware of `Nel` on a Windows-1252 text, where this byte is the ellipsis `…`.

`codeUnits` reads each element of the string as one character. On a `std::string`, no rule can then match a character above U+00FF; the generator cannot warn about it.

### Functions of the actions

| Function | Effect |
|---|---|
| `less(n)` | keeps the first `n` positions; a character is never cut, but given back whole |
| `get()` | reads a character into the lexeme, and returns it, or `eof` without moving |
| `unget()` | gives the last character back |
| `accept(l)` | makes `l` the current lexeme; any one but `eof_` |

They may be called only by the actions of the main-context rules, by the default action and by the unknown action: not by the action of `<<EOF>>`, by those of a pushed context, or from outside the lexer. An `assert` checks it in Debug.

- After a pushing rule, they apply to the whole lexeme. The effects of the actions of the pushed context are not undone when its text is given back.
- `\r\n` is one character for `less`, `get` and `unget` when `CrLf` is on.
- `accept(Lexeme::unknown_)` does not run the unknown action.

### Locations

- At the end of the input, both locations are the one after the last character.
- A line starts after each line end chosen by the option `lineEnds`.
- A start column greater than 1 means that the input starts in the middle of a line: `^` does not match there.
- `Lexer lexer(input, {})` is ambiguous with `%locations`, and does not compile.
- The main-context actions may call both functions. Those of a pushed context may only call `getBeginLocation()`, the beginning of the whole lexeme.
- `getEndLocation()` is not thread-safe, although it is `const`.

## Exact rules

### Invalid input

Invalid text is read, never rejected. Each byte that is not part of a valid UTF-8 sequence is one character, U+DC00 + its value, that is U+DC80 to U+DCFF; a lone UTF-16 surrogate is its own value. `.` and the negated classes match them. Valid text never gives these values, so a rule can report them:

```lex
%%
[\u{DC80}-\u{DCFF}]+        %name invalid_utf8
[^\u{DC80}-\u{DCFF}]+       %name text
```

The elements of a 4-byte string are not checked.

### Going back to a shorter match

When a longer match fails, the lexer goes back to the last complete one. With the rules `[0-9]` and `[0-9]\.\.[0-9]`, `1.a` gives `1`, and the next match starts at the `.`.

In the main context:

- Going back restores the `%state` data as it was at that match.
- If the last complete match is the one of a pushing rule, its context is pushed then. If the context fails, the lexer goes back to the last accepted lexeme, if any; no other pushing rule is tried.
- After a failed push, the lexer also goes back to its last accepted lexeme. Without one, the text is unknown, and with the default recovery it ends where the context failed.

In a pushed context:

- Only the position is restored, as no action has run yet for the match given up.
- A complete match is accepted at the end of the input: a `%pop` rule pops there.
- **A failed push is final**: the context of the pushing rule fails too, without trying a shorter match.

### Hidden rules

A rule all of whose matches are won by rules before it is removed from the automaton, with a warning. The lexer is the same without it: delete the rule, or move it up.

- The check is exact: a rule that can win for a single text, or only in the middle of a line, is kept without a warning.
- The lexeme stays in the enum, and an action may report it with `accept`.
- A rule that matches no text at all (`[[a]--[a]]`) gets no warning.

### Keyword tables

A **keyword** is a rule of the main context that matches a single text (`if`, `"if"`), or a text whatever its case (`(?i:select)`), also matched by a rule after it. Its **host rule** is the rule that would match the text without it, typically the identifiers. The keyword goes in a table when:

- no rule before it matches its text;
- its text is printable ASCII;
- neither it nor its host rule pushes a context or has a `/`, a `^` or a `$`. It may have an action.

And for a case-insensitive keyword:

- all its letters are in the group: `(?i:end)if` is refused;
- all its case variants have the same host rule: `[a-zA-Z]+` suits `(?i:select)`, `[a-z]+` does not;
- no rule before it that stays in the automaton matches one of its variants.

A keyword written `[sS][eE][tT]` is not recognized as one. The tables are `std::unordered_map`s, built once.

### Size of the generated code

A set of more than 8 intervals, typically a Unicode property, is stored once in the lexer as a table and searched by dichotomy. Smaller sets are conditions written in the code.
