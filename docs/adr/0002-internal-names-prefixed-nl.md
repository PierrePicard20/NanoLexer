# Internal names of the generated lexer start with `_nl_`

The generated lexer runs description code (actions, `%state` blocks, user code) as members of its own classes, so any of its internal names (`nbRead`, `get`, `lexer`, `onMatch`, the context methods named after the contexts...) could be hidden by, or clash with, a name of the lexer author. We prefix every internal name with `_nl_`, and the context methods with `_nl_ctx_` (`_nl_ctx_Comment`, the main context being `_nl_main`), instead of keeping a list of reserved words that nanolex looks for.

## Considered Options

- **A list of reserved words, warned on by nanolex** (the previous design): every common name (`get`, `lexer`, `current`) gave false positives on qualified uses (`std::get<0>`, `ptr.get()`), which called for a `%nowarn` directive, and the list had to be kept in step with the skeleton by hand, for each target language.
- **`nl_` without leading underscore**: in a lexer, `nl` reads as "newline" (`nl_count`), so a real collision is likely. A leading underscore followed by a lowercase letter is legal for class members in C++ (it is reserved only at global namespace scope); `__` and `_` followed by an uppercase letter are avoided, being reserved everywhere.

## Consequences

- The names of the lexer API (`lex`, `getMatchString`, `getMatchLength`, `getAcceptedLexeme`, `Lexeme`, `CharT`, `Traits`...) stay unprefixed. So does `current`: the user code section reaches the lexer state through it, which makes it part of the API.
- A context may now be named like any former internal name (`get`, `lexer`, `onMatch`). `main_context` stays forbidden: it remains the library's name for the main context (error messages, duplicate check), only its method becomes `_nl_main`.
- nanolex no longer looks for a list of words: it warns on any identifier starting with `_nl_` in description code. Such a use stays possible on purpose (e.g. `_nl_get()` to read ahead in an action), hence a warning and not an error.
