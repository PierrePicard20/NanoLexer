# Merging consecutive unknown text

The generated lexer does not merge the unknown text of consecutive failed attempts into a single unknown lexeme. Each failed attempt in the main context yields its own `unknown_` lexeme, cut according to the unknown recovery (`%recovery attempt|char`). On `Simple1`, `"Hello ***world"` yields three `unknown "*"` lexemes, not one `unknown "***"`.

## Why this is out of scope

Merging is a presentation choice that the lexer user can make outside the lexer, at no cost to the generated code: keep the last lexeme returned by `lex()`, and while the next one is also `unknown_`, extend its text instead of reporting it. The unknown lexemes of a run are contiguous in the input, so their texts concatenate exactly.

Doing it inside the generated lexer is not free. The lexer only knows a run of unknown text has ended once an attempt succeeds, so it must either:

- re-lex that successful attempt from a snapshot taken before it, or
- keep it as a pending lexeme (state after the attempt plus the accepted lexeme) and deliver it at the next call.

The pending-lexeme design was explored during triage. It introduces an ordering anomaly that cannot be avoided because the lexer state is copied as a whole and two states cannot be merged: the `<<UNKNOWN>>` action of the run runs on the state after the successful attempt. It therefore already sees the effects of `onStartLex()` and the sub-context actions of the lexeme that follows. For example, on `***"a\nb"`, with a line counter incremented inside strings, the `<<UNKNOWN>>` action would report `***` at line 2. A second directive (`%unknown split|merge`), its library setter, the pending state in the skeleton and the extra rules (no `onStartLex()` for the pending lexeme, delivering it in the same `lex()` call when the unknown lexeme is ignored) are a lot of surface for something the caller can do in a few lines without these trade-offs.

Before issue 02 of `subcontext-actions` the lexer did merge, but that relied on `unget()` and re-lexing, and double-counted the pushed-context actions of the successful attempt. Issue 02 deliberately moved to one unknown lexeme per failed attempt.

## Prior requests

- `.scratch/subcontext-actions/issues/04-merge-consecutive-unknown-text.md`: "Merge consecutive unknown text into one unknown lexeme"
