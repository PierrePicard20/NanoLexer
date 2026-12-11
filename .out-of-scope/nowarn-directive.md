# Silencing warnings with a `%nowarn` directive

nanolex has no directive to silence a warning in a description file (`%nowarn "std::get<"` or `%nowarn get`).

## Why this is out of scope

The directive was proposed because the reserved-word warning fired on legitimate code: the reserved words were common names (`get`, `lexer`, `current`), and the check matched whole identifiers without looking at what precedes them, so `std::get<0>(t)`, `ptr.get()` or `current.line` all warned.

The root cause was fixed instead ([ADR 0002](../docs/adr/0002-internal-names-prefixed-nl.md)): every internal name of the generated lexer starts with `_nl_`, and nanolex only warns on identifiers with that prefix. Code that does not deliberately reach into the lexer's internals no longer warns, so there is nothing left to silence. A deliberate use (`_nl_get()` to read ahead) is rare and the warning is the right signal for it.

The other warning, `return` in an action of a `%context` section, flags code that is wrong (only main-context actions return a value), so it should be fixed rather than silenced.

A directive would also cost a matching syntax (literal text or word, per section), rules for stale directives, and reader errors, for no remaining use.

## Prior requests

- `.scratch/nanolex-warnings/issues/01-nowarn-and-warnings-as-errors.md`: "Silence specific warnings with %nowarn, and treat warnings as errors" (the `-Werror` half was kept)
