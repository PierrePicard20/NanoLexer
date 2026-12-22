# A large character set is one table of intervals, tested by a binary search

A transition of the generated lexer on a set that is not made of single characters used to be one `if` listing every interval of the set: `(_nl_c>=a&&_nl_c<=b)||(_nl_c>=c&&_nl_c<=d)||...`. The code grew with the number of intervals and was repeated in every state with a transition on that set. Unicode sets are large (`\p{ID_Continue}` is about 800 intervals), and an identifier rule repeats its set in every keyword state: with a set of 60 intervals and 30 keywords, the header was 286 KB. Now a set of more than `largeSetThreshold` (8) intervals is a **large set**: each distinct one is a `static constexpr` table of its sorted intervals in the generated lexer, and each transition on it is one line, `if (_nl_inSet(_nl_setN, _nl_c))`, a binary search of that table. The complement of a set (a `MultiAntiInterval`, from `[^...]`) uses the table of the intervals it excludes, with the test negated, so a set and its complement share one table. The same lexer is now 75 KB, with 2 tables for 132 transitions.

Smaller sets keep their inline condition, and sets of single characters their `switch` cases: the generated code stays readable where it can, and a lexer without a large set produces the same header as before. At the threshold, the inline condition of 8 intervals (about 220 characters) is about as long as a call (about 25 characters) plus a table of 8 intervals (about 150 characters); the search function itself is written once per lexer.

## Considered Options

- **A table mapping each code point to an alphabet class, and `switch`es on the class** (as JFlex does): more compact when many large sets cross, but the states no longer show which characters they take, while the readability of the generated code is the point of NanoLexer.
- **Nested `if`s in binary-search order** (as re2c does): logarithmic at run time, but the code still grows with the intervals and is repeated in each state.
- **No threshold, every multi-interval set in a table**: small sets such as `[A-Za-z_]` would lose their readable condition for no gain.

## Consequences

- The tables and `_nl_inSet()` are members of the lexer class, emitted once (placeholder `$(LargeSets)` at the end of an existing line of the skeleton); the context methods of `_nl_State` use them. Their names start with `_nl_` ([ADR 0002](0002-internal-names-prefixed-nl.md)).
- The bounds are code points stored as `int`, not `CharT` values: the tables are the same for every string type. A value out of 0-0x10FFFF is in no table, so the complement takes it, as the inline `!(...)` did.
- The end of the input is tested before any transition: `eof` never reaches the search.
- Two transitions share a table only when their sets have exactly the same intervals: the transitions are rebuilt per state from the alphabet classes, so a state's set may differ from the rule's (the characters taken by the `switch` before it may be merged in).
- `getDebugString()` is unchanged: the tables are a matter of code emission only.
