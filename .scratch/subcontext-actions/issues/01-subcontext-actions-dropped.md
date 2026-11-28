# Actions of sub-context rules are dropped from the generated lexer

Status: resolved
Category: bug

## Problem

An action attached (`addOnMatchCode`) to a rule of a context other than the main context is silently missing from the generated lexer. (Triage found that this also holds for a rule that pushes a context: its code is recorded but never emitted.)

Cause: in `NanoLexer/NanoLexer.cpp` (`generateLexer`, second loop over `contextsData`), `id2OnMatchCode` is only filled for expressions whose action is `push`.

Reproduction: `testgen/cMultilineCommentLexer.cpp` attaches `line++; row = 1; nbCharToSubstract = getMatchLength();` to the `\n` rule of context `Comment`. That code appears nowhere in the generated `CommentsLexer.h`, so line counting inside a multiline comment is wrong.

## Design notes for the fix (not decided)

Proposed direction, discussed but postponed:

- Do not run sub-context actions immediately: append them to a list of deferred lambdas, run them just before the main-context action switch in `lex()`, and clear the list when leaving `lex()`.
- Backtracking: if sub-contexts can backtrack, clearing the whole list on backtrack would discard actions of matches that were already final (e.g. `/* a\nb\n*` then backtrack: the two `\n` actions must survive). Only lambdas recorded after the last retained accept point should be dropped. To check first: whether sub-contexts backtrack at all.
- An action must only run for a final match, never for a tentative accept.

See also [02-deferred-action-match-snapshot](02-deferred-action-match-snapshot.md).

## Agent Brief

**Category:** bug
**Summary:** Emit the actions of rules of pushed contexts in the generated lexer, run immediately on match, and let nanolex accept them (with a warning on `return`).

**Current behavior:**
An action attached with `Expression::addOnMatchCode()` to a rule of any context other than the main context never appears in the generated lexer. This holds for plain rules, `%pop` rules and `%push` rules alike (for a pushing rule the code is recorded in the id-to-code map handed to the context emitter, but the push branch of the emitter never prints it). Example: the `\n` rule of context `Comment` in the `Comments` lexer of `testgen` has `line++; row = 1; nbCharToSubstract = getMatchLength();`, which is absent from the generated `CommentsLexer.h`, so line and row are wrong after a multiline comment.
nanolex refuses such a description with the error "action on a rule of %context '<name>' without %push is not supported yet, it would be dropped (...)".

**Desired behavior:**
- **Immediate execution.** The action of a rule of a pushed context runs at the moment that rule matches, inside the generated context method, then the context goes on (next match, or return on `%pop`). The "deferred lambdas" design notes above are superseded and must not be implemented.
- **Pop rule:** the action runs, then the context returns successfully.
- **Push rule in a pushed context:** the action runs only after the pushed context returns successfully, just before the current context goes on, so it sees all the text consumed up to the matching pop (same rule as a pushing rule of the main context). If the pushed context fails, the action does not run.
- **What an action sees:** `getMatchString()` / `getMatchLength()` keep their current behavior in a pushed context: the text of the lexeme read so far, from the start of the main-context lexeme to the end of the current match. The `Comments` lexer relies on this (`nbCharToSubstract = getMatchLength()` then `row += getMatchLength() - nbCharToSubstract`). Do not change it.
- **Known, accepted limitation:** when a push fails and the main context abandons the lexeme and re-lexes its text, the actions already run inside the pushed context have run once and may run again on the re-lexed text (e.g. `/* x\n` then end of input counts the `\n` twice). This is accepted for now; it will be fixed together with [02-deferred-action-match-snapshot](02-deferred-action-match-snapshot.md). Do not work around it, and do not modify issue 02.
- **nanolex:** the "not supported yet" error is removed: an action on any rule of a `%context` section is accepted and emitted.
- **nanolex warning on `return`:** only a main-context action may return a value. When the action of a rule of a `%context` section, or the `<<UNKNOWN>>` action of a `%context` section, contains the whole word `return` (not preceded or followed by a letter, digit or `_`), nanolex reports a warning. Comments and string literals in the code are not parsed: a `return` there also warns (accepted false positive). `returned`, `return_code`, `noreturn` do not warn.
  - The reader result (`NanoLexer::Description`) gets a `warnings` list next to `errors`, with the same location format plus a `warning: ` prefix, located at the line of the rule (or of the `<<UNKNOWN>>` line), e.g. `file.nl(4): warning: action on a rule of %context 'Comment' contains 'return'; only main-context actions return a value` and `file.nl(7): warning: <<UNKNOWN>> action of %context 'Comment' contains 'return'; only main-context actions return a value`.
  - Warnings never block generation: the generator is still produced, the `nanolex` CLI prints the warnings to stderr and exits with 0 when there is no error.

**Key interfaces:**
- `LexerGenerator::generateLexer()`: the id-to-action map given to each non-main `LexerContext` must contain every rule of that context that has action code, not only pushing rules.
- `LexerContext` / `State` C++ emission of a non-main context: the push branch must emit the action after a successful return of the pushed context; plain and pop branches already emit it once the map is filled (verify).
- `NanoLexer::Description`: new `std::vector<std::string> warnings` member; `readDescription()` fills it.
- `nanolex` CLI: prints warnings, exit code unchanged by warnings.
- Generated lexer `Comments` (testgen) and `NlComments` (`tests/nl`): regression targets.

**Acceptance criteria:**
- [x] In the generated `Comments` lexer, after lexing a multiline comment containing newlines (`\n` and `\r\n`) followed by more text, `getCurrentLine()` and `getCurrentRow()` are correct (tested in the Comments lexer test case).
- [x] `NlComments.nl` puts a line-counting action on the newline rule of `%context Comment`; a test checks line counting through a multiline comment in the nanolex-generated lexer.
- [x] A new minimal `.nl` lexer pushes a context from a pushed context (e.g. a `"..."` string inside a comment) with an action on the pushing rule; tests check that the action runs after the inner pop and sees the text up to it, and that it does not run when the inner context fails.
- [x] A `%pop` rule with an action in a pushed context runs its action (covered by one of the lexers above).
- [x] The DescriptionReader test that expected the "not supported yet" error now expects no error for the same descriptions.
- [x] DescriptionReader tests for the warning: `return` in a `%context` rule action warns at the rule line; `return` in a `%context` `<<UNKNOWN>>` action warns; `returned` / `return_code` do not warn; `return` in a main-context action does not warn; a description with only warnings still yields a generator.
- [x] The `nanolex` CLI exits with 0 on a description with warnings and no errors, and prints the warnings to stderr.
- [x] The full test suite passes.

**Out of scope:**
- Deferred execution of sub-context actions, match snapshots, and the double execution on an abandoned lexeme (issue 02; do not edit issue 02).
- A warning channel in the `LexerGenerator` library API (the `return` warning is nanolex only).
- Backtracking inside pushed contexts, and any other behavior of the context emitter beyond emitting actions.
- Parsing C++ comments or strings to refine the `return` detection.

## Comments

> *This was generated by AI during triage.*

> *This was generated by AI during implementation.*

Implemented (plain and `%pop` rules were already emitted since 38c270c):
- `State::printAction` (`NanoLexer/LexerBuilder.cpp`): in a non-main context, the action of a `%push` rule is emitted inside the success branch, `if (Ctx()){<action>goto state0;} else ...`, so it runs only after the pushed context returns successfully. The push+pop branch of `printAction` (`return Ctx();`) is left unchanged: a rule cannot both push and pop, because `Expression` holds a single `ActionOnMatch` value and the reader accepts one command per rule, so that branch is unreachable.
- nanolex: the "not supported yet" error is removed. `Description::warnings` reports a whole-word `return` in a `%context` rule action (at the rule line) or a `%context` `<<UNKNOWN>>` action (at its line). The CLI prints the warnings to stderr after the errors and keeps exit code 0.
- Tests: `NlComments.nl` counts lines inside comments. It has an `nbCharToSubstract` member, reset by the main-context actions because nanolex has no on-start-lex directive. The new `NlNestedPush.nl` pushes a `"..."` string from a comment, with an action on the pushing rule and on the `%pop` rule. DescriptionReader tests cover the warnings, and `NanolexTest.CliPrintsWarningsAndSucceeds` runs the CLI (path given by the `NANOLEX_EXE` compile definition, unique temp folder per run). Full suite: 158 tests pass.
- Out of scope, not fixed: in a pushed context, an accepting state that has outgoing transitions and belongs to a `%push` rule never pushes. The end of `State::toCpp` only handles pop and `goto state0_noread`, so such a rule's action would run without the push. Filed as [03-push-on-fallthrough-never-pushes](03-push-on-fallthrough-never-pushes.md).
