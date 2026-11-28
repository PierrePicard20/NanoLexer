# Silence specific warnings with %nowarn, and treat warnings as errors

Status: needs-triage
Category: enhancement
Related: [subcontext-actions 02](../../subcontext-actions/issues/02-deferred-action-match-snapshot.md)

## Problem

nanolex warns when description code uses a reserved word (`nbRead`, `lexer`, `get`, `main_context`, the context names, `onMatch`, `onStartLex`, `onCreate`, `lexemeFound`; plus `current` and `saved` in the user code section). The match is a whole-identifier match that does not look at what precedes the word, so legitimate code warns too:

- `std::get<0>(t)`, `ptr.get()`, `it->get()` in an action warn on `get`;
- `x.lexer` warns on `lexer`;
- lexer-side user code must reach the state through `current` (`return current.line;`), so every description whose user code reads the state warns on `current`.

This is intended: the warning stays on by default, since a qualified use can still hide a real mistake. What is missing is a way for the lexer author to acknowledge a known false positive, and, the other way round, a way to make a build fail on any warning (CI).

## Desired behavior (draft, to be decided at triage)

### `%nowarn "<text>"`

- Definitions-section directive taking one quoted string, e.g. `%nowarn "std::get<"`, `%nowarn "current."`.
- A reserved-word occurrence is not reported when it lies inside an occurrence of the `%nowarn` text in the same checked code (action, `%state` block, user code section). The text is matched literally (no regex), case-sensitive.
- "One warning per word per checked text" (current rule) applies to the occurrences that remain: a suppressed `get` in `std::get<0>` does not hide an unsuppressed `get()` later in the same action.
- Several `%nowarn` directives accumulate; the order does not matter.
- Errors (located, `file.nl(N): ...`): missing or unterminated string, empty string, text after the string, `%nowarn` in the rules or user code section.

### Warnings as errors

- New CLI option `-Werror` (like GCC/Clang): `nanolex file.nl -o <dir> -Werror`. Name decided with the maintainer.
- With the option, any remaining warning (after `%nowarn`) makes nanolex print the warnings, write no file and exit with status 1, as for errors. Without it, nothing changes: warnings are printed to stderr and never block generation.
- The usage line and the `nanolex` documentation mention the option.

## Open questions

- **Scope of `%nowarn`.** Reserved-word warnings only, or also the `return` warning of [subcontext-actions 01](../../subcontext-actions/issues/01-subcontext-actions-dropped.md) (`return` in a pushed-context action)? If both, by which text: the code text (`%nowarn "return"`), or a warning kind (`%nowarn reserved current`, `%nowarn return`)?
- **Text vs word.** Is a literal text around the occurrence (`"std::get<"`) the right key, or should `%nowarn` name the reserved word, optionally per section (`%nowarn current usercode`)? The text form is finer-grained (silences `std::get<` but not a bare `get()`), the word form is simpler to explain.
- **Unused `%nowarn`.** Should a `%nowarn` that suppresses nothing warn itself (helps cleaning up stale directives)?
- **Prefix with `-Werror`.** Keep the `warning:` prefix in the printed lines, or print them as `error:`?
- **Library side.** Stays a nanolex-only feature (the library emits no warnings), unless decided otherwise.

## Acceptance criteria (draft)

- [ ] `%nowarn "std::get<"`: `std::get<0>(t)` in an action does not warn; a bare `get()` in the same action still warns at the rule line.
- [ ] `%nowarn "current."`: `return current.line;` in the user code section does not warn; a bare `current` elsewhere in that section still warns at its line.
- [ ] Several `%nowarn` accumulate; a description with only suppressed warnings has an empty `warnings` list.
- [ ] Reader errors: missing, unterminated or empty string, text after the string, `%nowarn` outside the definitions section.
- [ ] CLI: with `-Werror`, a description with a warning exits with status 1 and writes no file; without the option, it exits with 0 and generates the lexer; with the option and no remaining warning, it generates normally.
- [ ] The test `.nl` files that read their state from user code (`NlComments`, `NlNestedPush`, `NlUserCode`, `NlTyped`...) use `%nowarn` and build without warnings.
- [ ] The full test suite passes.
