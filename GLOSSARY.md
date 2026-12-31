# Glossary

**Lexer generator**: the NanoLexer library. Builds a lexer model from regular expressions and emits a header-only lexer class.

**Frontend**: a command-line tool that reads a description file and drives the lexer generator to produce a lexer. An alternative to using the library directly; it does not replace it.

**Description file**: the Lex-like input file of the frontend (`.nl`). Has three sections: definitions, rules, user code.

**Context**: a named set of rules matched together. Contexts are managed as a stack: a rule may push another context or pop the current one. Unlike Lex start conditions, only the main context produces lexemes.

**Rule**: a regular expression of a context, with its lexeme name, its optional action and its optional push or pop of a context. Added with `addExpression()` in the library, or as one line of the rules section of a description file. A macro is not a rule: it belongs to no context and matches nothing by itself.

**Main context**: the context the lexer starts in, at the bottom of the context stack. Only its rules produce lexemes; the text consumed by a pushed context, up to the matching pop, becomes part of the lexeme that pushed it.

**Lexeme**: a unit of text reported by the lexer: matched by a main-context rule, possibly extended or shortened by its action.

**Lexeme name**: the identifier of a main-context rule's lexeme, or of a declared lexeme; the `Lexeme` enum element is the name followed by `_`. Given explicitly (`%name` on a rule, or the name argument of `addExpression`), otherwise generated: the expression itself when it is made only of letters (typically a keyword: `if` gives `if_`), the letters of a case-insensitive group made only of letters (`(?i:if)` gives `if_`), else `_lexeme_N`. Rules of a pushed context are named the same way (without `%name`), though they produce no lexeme. A name is unique within its context.

**Declared lexeme**: a lexeme name with no rule, that an action reports for the text its rule matched with `accept()` (for example a JavaScript regex, matched by the rule of `/`). Declared by `%lexeme` or `declareLexeme()`. It belongs to no context.

**Keyword**: a main-context rule that matches exactly one text, or one text and all its case variants (`(?i:if)`), which its host rule also matches (typically `if` and an identifier rule). When keyword tables are on, the lexer may recognize it by looking up the text matched by its host rule among that rule's keywords, instead of by states of its own; the lexeme and the action are those of the keyword either way.
_Avoid_: reserved word, literal rule

**Host rule**: the rule that would match a keyword's text if the keyword's rule did not exist: a main-context rule of lower priority, without push, trailing context or anchor, that is not itself a keyword recognized by a table. It is the same rule for all the case variants of a case-insensitive keyword. A lexer may have several host rules, each with its own keywords.
_Avoid_: identifier rule

**Hidden rule**: a rule that is never accepted, though it matches some text, because rules before it in its context match all its texts, wherever they are on a line. It is removed from the automaton with a warning; its lexeme remains, and an action may still report it. A rule that matches no text is not a hidden rule.
_Avoid_: dead rule, useless rule, shadowed rule

**Action**: code run when a rule matches, in any context. Only a main-context action may return a value to the caller of the lexer.

**Default action**: the action run for a main-context lexeme whose rule has no action of its own.

**Ignored lexeme**: a lexeme whose action (its own, or the default action) does not return a value. The lexer moves on to the next lexeme.

**Unknown text**: input that matches no rule of the current context. Not an error: the lexer reports or skips it as described. Distinct from an error, which is a defect of the lexer or of its description.

**Unknown recovery**: how the lexer goes on after unknown text in the main context. *Skip attempt* (default): everything the failed attempt read is one unknown lexeme, the effects of the actions run meanwhile are kept. *Skip one char*: the unknown lexeme is one character, the lexer state is restored and lexing restarts at the next character.

**Lexer state**: the copyable part of a generated lexer that actions see and modify: the length read so far in the current lexeme plus the user data declared with `%state`. Saved at each accept of the main context; a rollback to this accept restores the saved lexer state, undoing the effects of the actions run since.

**Rollback**: returning to the last complete match when the lexer read further without completing a longer one. In the main context, if this match is one of a plain rule, it is the last accept: the rollback restores the saved lexer state. If it is one of a pushing rule, only the position is restored, then the context is pushed (the **late push**). A pushing rule is accepted there only once its pushed context has returned successfully: a match of it whose push has not run is never an accept. When the push fails, late or not, the lexer returns to the last accept, if any, and tries no other pushing rule. It does not fall back to a lower-priority rule matching the same text: as for any rule, only the highest-priority rule matching a given text can be accepted. In a pushed context, it returns to the last complete match of the current match attempt, before any action or push of its rule has run: only the position is restored. The match is then final: if its rule pushes a context and this push fails, the context fails too, without trying a shorter match.

**Internal name**: a name of the generated lexer that is not part of its API, such as its position in the input, the methods running the actions and the context methods. Every internal name starts with the reserved prefix `_nl_` (context methods: `_nl_ctx_<context name>`), so that description code cannot collide with one by accident.
_Avoid_: reserved word

**Lexer API**: the names of the generated lexer that description code and callers are meant to use (`lex`, `getMatchString`, `getMatchLength`, `getAcceptedLexeme`, `Lexeme`, `less`, `get`, `unget`, `accept`, `eof`, `Options`, with locations `Location`, `getBeginLocation` and `getEndLocation`, ..., and `current`, through which the user code section reaches the lexer state). They carry no prefix.

**Macro**: a named regular expression, not tied to any context, that rules reference by name.

**Quoted string**: text between double quotes in a regular expression (`"/*"`): every character stands for itself, except the character escapes (`\n`, `\"`, `\\`, `\0`, `\u{...}`, ...), which keep their meaning; a macro reference or a POSIX class there is text, a class escape (`\d`) is an error. A **verbatim expression** (`addVerbatimExpression()`) is a rule whose whole expression is a text, matched exactly.

**Predefined class**: a named character set with an ASCII definition, whatever the input: `\d`, `\w`, `\s`, their complements and the POSIX classes (`[:alpha:]`).

**Unicode property class**: the character set `\p{...}` of the code points that have a property of the Unicode Character Database (`\p{Lu}`, `\p{sc=Greek}`, `\p{XID_Start}`), or its complement `\P{...}`. Unlike a predefined class, it is not limited to ASCII, and its content depends on the Unicode version of the lexer generator.
_Avoid_: Unicode category (only one of the properties)

**Set operation**: inside brackets, the difference `A--B` or the intersection `A&&B` of two classes, its operands: bracketed (nested), predefined or Unicode property classes, never a character or an interval.

**Case-insensitive group**: the part `(?i:r)` of a regular expression, where each character and each interval written also matches its case equivalents. Two characters are case equivalents when they have the same simple case folding in Unicode, and are both ASCII or both not. Predefined and Unicode property classes are unchanged there.
_Avoid_: caseless, flag

**Trailing context**: the part `s` of a rule `r/s`: text that must follow `r` for the rule to match, but that is not part of the lexeme and is read again by the next match. Unrelated to a *context*, which is a set of rules.

**Anchor**: a mark restricting where a rule may match: `^` at the start of a rule (beginning of a line), `$` at its end (end of a line). It matches no text by itself.

**Character**: one value read by the rules: a Unicode code point decoded from the input, or one element of the input when the lexer reads code units. A character may cover several positions: a UTF-8 sequence, a UTF-16 surrogate pair, a line end read as `\n`. An element of the input that is not part of valid encoded text is still one character.
_Avoid_: char (for an element of the input string)

**Large set**: a character set of a transition with more intervals than a threshold (8). The generated lexer holds it once, as a table of its intervals that every transition on the set, or on its complement, searches; a smaller set is an inline condition in each transition.

**Position**: one element (code unit) of the input string. The match string and the match length are counted in positions, and so is the argument of `less(n)`; `get()` and `unget()` move by characters.

**Location**: a point of the input given as a line and a column, both starting at 1; the column counts characters. A lexeme has two: its beginning, and its end, just after its last character. A new line starts after each line end read by the lexer, so a rule with the anchor `^` can match exactly where the column is 1. The input starts at line 1, column 1, unless the user of the lexer gives another start location, for a text that is a fragment of a larger one.
_Avoid_: position (an index in the input string)

**Line end**: the character `\n`; for the anchor `$`, also the end of the input. The user of a generated lexer may choose, with an option of its constructor, other line ends that it reads as a single `\n`, for all the rules: `\r\n`, a `\r` not followed by `\n`, NEL (U+0085), LS and PS (U+2028, U+2029), VT and FF (U+000B, U+000C). A character not chosen is an ordinary character for `.`, `^` and `$`.
