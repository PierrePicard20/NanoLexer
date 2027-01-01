# Pushing and popping contexts from action code

A context is pushed and popped only by the commands of a rule (`%push C`, `%pop`, `setPushContext()`, `setPopAction()`), never by code in an action. There is no `pushContext()`, `popContext()` or abort function in the generated lexer.

## Why this is out of scope

The goal was to lift a limitation for conditional cases: a pop that depends on what was opened (C++ raw strings `R"delim(...)delim"`, Rust `r##"..."##`, Lua `[==[`, heredocs), or a push that depends on the lexer state (JavaScript `/`, a division or the start of a regex). A grilling session on 2026-12-17 explored it and found the cost out of proportion:

- The context stack is the C++ call stack: `%push C` is a call to the context method, `%pop` a `return true;`. A pop from a function cannot return from the context method in place of the action, so it can only be a request applied after the action.
- In the main context, an action runs in `_nl_onMatch()`, once the rollback is decided. A push from there runs too late to fall back to a shorter match when it fails, unlike a `%push` rule, which is not an accept point until its context returns. A failed push needs its own rules (restore the state, an abort function mapping to unknown text).
- In a pushed context, the action of a plain rule may run with the character after the match already read: a push or a pop there loses it. *(No longer true since 2027-01-01: this character is given back before the action, see [subcontext-actions 07](../.scratch/subcontext-actions/issues/07-action-sees-character-after-match.md). The decision stands for the other reasons.)*
- The generator can no longer prove that a context has a pop rule, an error today, and `getDebugString()` no longer shows the pushes and pops.

Instead, the conditional cases are handled by main-context actions that read past their match with `get()`, give characters back with `unget()` or `less()` (see [action-read-ahead 01](../.scratch/action-read-ahead/issues/01-get-unget-in-main-context-actions.md)), and report a lexeme no rule has with `%lexeme` and `accept()` (see [declared-lexemes 01](../.scratch/declared-lexemes/issues/01-declare-lexeme-and-accept.md)). Both cases were prototyped this way with no change to the generated state machine. A conditional declarative form (`%pop if (...)`) was considered too, and dropped for the same solution.

The limit that remains: reading ahead is allowed in the main context only, so a construct needing it inside a pushed context cannot be lexed.

## Prior requests

- Grilling session of 2026-12-17: "push and pop contexts from action code, in addition to `%push` and `%pop`"
