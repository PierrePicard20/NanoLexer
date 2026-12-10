# Generate a minimal DFA for each context

Status: resolved
Category: enhancement

## Problem

`LexerContext::ComputeLexer()` (`NanoLexer/LexerBuilder.cpp:507`) builds the DFA of a context by the followpos construction, then simplifies it by repeatedly merging states that `State::operator==` finds equal (same accepted lexeme, same transitions to the same states), until nothing changes. The result is often not the minimal DFA, for three reasons:

1. **Character sets are compared by address.** `State::operator==` compares `iter1->first.intersectAll(...)` and `iter2->first.intersectAll(...)`, which are `const Set*`: two transitions on the same character coming from two different leaves of the tree are never equal, so states that differ only by the leaf they come from are never merged.
2. **Transitions are compared in order.** Two states with the same transitions listed in a different order are not equal.
3. **Merging finds only the smallest equivalence.** Starting from "all states are distinct" and merging equal ones never merges states that are equivalent through a cycle (each one leads to the other): two states are merged only once their targets have already been merged.

Reproduced with `nanolex` (main context, generated code abridged):

| Rule | States generated | Minimal DFA | Equivalent rule, which gets the minimal DFA |
|---|---|---|---|
| `a(xx)*x?` | 3: `s1 -x-> s2`, `s2 -x-> s1`, both accept 1 (cause 3) | 2: `s1 -x-> s1` | `ax*` |
| `(ab)\|(cb)` | 3: `s1` and `s2` both `-b-> accept 1` (cause 1) | 2 | `(a\|c)b` |

Each extra state is a copy of the `switch` of the state in the generated code: the lexers are bigger than needed, and two equivalent rules give different code.

## Expected behavior

- After the followpos construction, each context's DFA is minimized by partition refinement (Hopcroft, or Moore, which is simpler and fast enough for the sizes at hand), replacing the current merge loop:
  - The alphabet is first split into disjoint classes: the intervals of 0-255 (later 0-0x10FFFF, see [unicode 01](../../unicode/issues/01-code-points-beyond-latin1.md)) on which every transition of the context is constant. This handles the negated sets (`MultiAntiInterval`, `.`) and replaces the comparison of set addresses by a comparison of classes.
  - A missing transition goes to an implicit dead state, which is part of the partition.
  - The initial partition groups states by accepted lexeme id (`-1` for none). Everything the generated code does in an accepting state (action, push, pop, accept in the main context, `state0` / `state0_noread` in a sub-context) depends only on that id, so states with the same id and equivalent transitions behave the same.
- After minimization, the transitions of each state are rebuilt: the classes going to the same target are merged into one set, so each state has at most one transition per target, as `removeRedundantTransitions()` ensures today.
- State numbering is deterministic and independent of memory addresses: `s0` is the initial state, the others are numbered in breadth-first order from `s0`, following each state's transitions in increasing order of their smallest character. Debug strings must not change from one run or one compiler to another.
- The generated lexer behaves exactly as before on every input (same lexemes, same actions run, same rollbacks): minimization preserves the accepted lexeme of every prefix.
- Code generation handles what minimization can create and today's DFAs may not have, in particular a transition back to the initial state (`state0` label in the main context; see `IsRecursiveState()` and `withState0`).
- `m_mapState` (position set to state) no longer describes the final states: keep it only for the construction, or drop it (`getMapState()` has no caller outside `LexerBuilder.cpp`).

## Tests

- DFA-structure tests (`LexerTestCase.cpp`, through `LexerFixture`): `a(xx)*x?` gives the same debug string as `ax*`, and `(ab)|(cb)` the same as `(a|c)b`; a case with a negated set (`[^a]x|bx`), a case with several lexemes where equivalent states accept different ids and must not be merged, and a sub-context case (pop and push rules).
- Existing debug strings that change (numbering or fewer states) are updated; for each, check by hand that the new DFA is equivalent and has no more states than the old one.
- Every generated-lexer test (`CppLexerTestCase`, `CommentLexerTestCase`, `tests/nl/...`) passes unchanged: they check behavior, not structure.
- Report in the issue the state counts of `CppLexer` before and after.

## Notes

- `State::operator==` is used only by the merge loop; it can go with it.
- Minimization runs per context; a state of one context is never merged with a state of another.
- Related: [generator-errors 07](../../generator-errors/issues/07-inverse-set-condition-is-wrong.md) (conditions emitted for sets): rebuilt transitions may produce sets that today's DFAs do not, so the code generation of sets must be correct for any `MultiInterval` / `MultiAntiInterval`.

## Comments

> *This was generated by AI during triage.*

Created on 2026-12-06 at the maintainer's request, after the comparison with Lex, whose DFAs are minimized. The two examples were checked by generating them with `nanolex` (Debug build).

**Open questions for the maintainer:**

- Hopcroft (O(n log n), more code) or Moore (O(n²) in the worst case, simpler)? Moore is recommended: contexts have at most a few hundred states (`CppLexer`: about 370 state labels in its generated header, all contexts together).
- Accept that the debug strings of existing tests change (state numbering), or keep today's numbering scheme where possible?

> *This was generated by AI during triage.*

Triaged on 2026-12-07. Both examples reproduced with `nanolex` (Debug build): `a(xx)*x?` generates `state1 -x-> state2 -x-> state1`, both `accept 1`, where `ax*` has one state; `(ab)|(cb)` generates two states with the same code (`case 'b': accept 1; return true;`), where `(a|c)b` has one. No existing minimization in the code (searched for minimization, partition, Hopcroft, Moore); nothing related in `.out-of-scope/`.

**Decisions (maintainer, 2026-12-07):**

- Moore's partition refinement, not Hopcroft.
- Existing debug strings may change; the breadth-first numbering below replaces today's numbering, which already has gaps after merges.
- ~~Blocked by generator-errors 07~~ — withdrawn the same day, see the correction below.

## Agent Brief

**Category:** enhancement
**Summary:** Replace the state-merging loop of each context by a Moore minimization, so each context gets its minimal DFA with a deterministic numbering.

**Current behavior:**
`LexerContext::ComputeLexer()` builds a context's DFA by the followpos construction (one `State` per `PositionSet`), then repeatedly removes redundant transitions and merges states that `State::operator==` finds equal. That comparison checks character sets by address (the `const Set*` from `intersectAll`) and transitions in list order, and the loop only merges states whose targets are already merged. So equivalent states coming from different leaves, or equivalent through a cycle, are kept: `a(xx)*x?` gets one more state than `ax*`, `(ab)|(cb)` one more than `(a|c)b`. State ids are assigned at creation and keep the gaps left by merged states.

**Desired behavior:**
- After the followpos construction, each context's DFA is minimized by Moore's partition refinement, replacing the merge loop:
  - The alphabet (0-255) is first split into disjoint classes on which every transition of the context is constant; transitions are compared by class, never by set address. Negated sets (`MultiAntiInterval`, `.`) are handled by this split.
  - A missing transition goes to an implicit dead state that takes part in the partition and is never emitted.
  - The initial partition groups states by accepted lexeme id (`-1` for none). Everything the generated code does in an accepting state (action, push, pop, accept in the main context, `state0` / `state0_noread` in a sub-context) depends only on that id.
  - Minimization runs per context; states of different contexts are never merged.
- After minimization, each state's transitions are rebuilt: the classes going to the same target are merged into one set, so a state has at most one transition per target. The rebuilt sets are allocated in the generator's arena (ADR 0001: nodes and sets live in the per-generator `Arena` and are never freed one by one).
- Numbering is deterministic and independent of memory addresses: `s0` is the initial state; the others are numbered breadth-first from `s0`, following each state's transitions in increasing order of their smallest character. The same input gives the same debug string on every run and compiler.
- The generated lexer behaves exactly as before on every input: same lexemes, same actions, same rollbacks (minimization preserves the accepted lexeme of every prefix).
- Code generation handles what minimization can create, in particular any transition back to the initial state: the `state0` label must be emitted whenever a transition targets state 0, in the main context as well as in sub-contexts (today this depends on `State::IsRecursiveState()`, which only sees self-loops of state 0, and on `withState0`).
- `State::operator==` and the merge loop are removed. The `PositionSet` → `State` map (`m_mapState`, `LexerContext::getMapState()`) no longer describes the final states: keep it only for the construction or drop it (`getMapState()` has no caller outside the builder).

**Key interfaces:**
- `LexerContext::ComputeLexer()`: the merge loop is replaced by the minimization; the context's list of states (`getStates()`) holds the minimal states, `s0` first, in the new numbering.
- `State`: transitions (`getTransitions()`, a list of `(set, State*)`), `GetId()`, `getIdLexAccepted()`, the reference count used to decide whether a `stateN:` label is emitted. These must stay consistent after minimization (reference counts recomputed on the final DFA).
- `LexerGenerator::getDebugString()`: format unchanged (`s0:'a'->s1;...else->accept N;`), content follows the new numbering.

**Acceptance criteria:**
- [x] DFA-structure tests (`LexerFixture`): `a(xx)*x?` gives the same debug string as `ax*`; `(ab)|(cb)` the same as `(a|c)b`.
- [x] A DFA-structure test with a negated set (`[^a]x|bx`) gives the minimal DFA.
- [x] A test with several lexemes where states with identical transitions accept different ids shows they are not merged.
- [x] A sub-context test (push and pop rules) gives the minimal DFA of each context, with no state shared between contexts.
- [x] Existing debug strings that change are updated; for each one, the new DFA was checked by hand to be equivalent and to have no more states than the old one.
- [x] Every generated-lexer test (`CppLexerTestCase`, `ArithmeticLexerTestCase`, `CommentLexerTestCase`, `SimpleLexer1TestCase`, the `tests/nl/` lexers) passes unchanged.
- [x] Running the generator twice on the same input gives identical debug strings and identical generated headers.
- [x] The number of states of `CppLexer` (per context, before and after) is reported in this issue's comments.
- [x] `ArenaLeakTestCase` still passes in Debug.

**Out of scope:**
- Code points beyond 0-255 (unicode 01); the class split should not assume 256 is hard-coded more than today's code already does.
- Fixing the inverse set conditions (generator-errors 07, independent of this issue).
- Hopcroft's algorithm or any performance work beyond Moore.
- Changing the shape of the generated code (switch + `goto stateN`) other than what new transitions to state 0 require.
- Changing the debug string format.

> *This was generated by AI during triage.*

**Correction (2026-12-07):** this issue is not blocked by generator-errors 07. The builder only emits set conditions with `inverse = false`, and that path is correct for every set, including the "all but" sets (`MultiAntiInterval`) that rebuilt transitions may produce. The wrong conditions of 07 are on the `inverse = true` path, which no generated code uses. The two issues can be done in any order.

> *This was generated by AI during implementation.*

**Implemented (2026-12-07)**, uncommitted on branch `dfa-minimization`.

- `LexerContext::ComputeLexer()` (`NanoLexer/LexerBuilder.cpp`) now works in four steps:
  1. **Alphabet classes.** The alphabet is split by the bounds of the sets of every position reachable from `firstpos`; the end is `numeric_limits<CHARSET_TYPE>::max() + 1`, not a literal 256.
  2. **Followpos construction over the classes.** There is one state per position set, and the next state is computed for each class. This replaces `BreakByPositionSet`.
  3. **Moore refinement.** The dead state takes part, and the first partition is by accepted id.
  4. **Rebuilding.** One `State` is created per reachable block, with one transition per target.
- **Order of the rebuilt transitions** (the generated code is still switch + `goto stateN`):
  - Targets made only of single characters come first, as `case` labels of the switch. Several labels can share one target, e.g. `case 'a': case 'c': goto state1;`.
  - The other targets follow as `if` conditions. A condition may include characters of the switch cases when that makes it simpler, so `'a'->s1;['a'-'z']->s2` keeps its old form.
  - When every character has a target, the condition with the most intervals becomes the `else` (a `WholeSet` condition).
  - The smallest representation is chosen for each set: an interval, a `MultiInterval`, or a `MultiAntiInterval`.
- **Numbering.** `s0` is the initial state, and the others are numbered breadth-first, visiting targets in increasing order of their first character. One detail goes beyond the brief: the final states (those without transitions, which are never printed or labelled) are numbered after every state with transitions, so the printed ids have no gaps.
- **Code generation.** The `state0:` label is emitted whenever state 0 is a target (its reference count) or a sub-context needs it. `State::IsRecursiveState()` is removed.
- **Removed code:**
  - `State::operator==`, the merge loop, `ComputeNextStates`, `removeRedundantTransitions` and `replace`.
  - `m_mapState` and `getMapState()`, `std::less<State>`, and the unused `m_AcceptState`.
  - The `PositionSet` helpers that no longer have a caller: `BreakByPositionSet` and its breaker, `intersectAll`, `removeEachIn`, `hasOnlySingleChar`, `with` and `toDebugString`.
- **Tests:**
  - New DFA-structure tests in `tests/LexerTestCase.cpp`:
    - `MinimalDfaWithCycle` and `MinimalDfaMergesStatesFromDifferentLeaves` check the two examples of this issue.
    - `MinimalDfaWithNegatedSet` uses `([^a]x)|(bx)`. The parentheses are needed because `[^a]x|bx` parses as `[^a](x|b)x`.
    - `MinimalDfaKeepsStatesAcceptingDifferentLexemes` and `MinimalDfaGoesBackToInitialState` check the other two cases.
    - `MinimalDfaOfEachContext` covers three contexts with push and pop rules.
    - `DebugStringIsDeterministic` runs the same generator twice in one process.
  - New generated lexer `tests/nl/NlBackToStart.nl`, tested by `NanolexTest.TransitionsBackToInitialState`. Its DFAs go back to `state0` in the middle of a match, in the main context and in a sub-context. On `main`, the old (non-minimal) DFA of this lexer generates a sub-context with two `state0:` labels (error C2045).
  - Updated debug strings: `Lexer02` to `Lexer08`, `PushingRulesPrintTheirPushedContext` and `PlainRulesOfPushedContextPrintStartState`. Each one changes only in numbering and transition order, with the same number of states as before, and each was checked by hand to be the same DFA.
  - Results: 238 tests pass in Debug, including `ArenaLeakTestCase`, and 237 in Release.
  - Running `testgen` and `nanolex` (all of `tests/nl/`) twice, in separate processes, gives 20 byte-identical headers.
- **`CppLexer` state counts** (states emitted in the generated header):

  | Context | Before | After |
  |---|---|---|
  | `main_context` | 371 | 371 |
  | `Comment` | 3 | 3 |

  The old DFA of `CppLexer` was already minimal in state count. The header still shrinks from 154,801 to 143,896 bytes, because single characters going to the same target now share one `case` line.
- **Left as is** (from the code review): the `dynamic_cast` chains over the set types in `LexerBuilder.cpp` (`intervalsOf`, `addBounds`, `contains`) could become virtual methods of `Set`. That would fit with [unicode 01](../../unicode/issues/01-code-points-beyond-latin1.md). `ComputeLexer()` is long, with its steps numbered in comments.
