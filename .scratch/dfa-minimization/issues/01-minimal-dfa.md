# Generate a minimal DFA for each context

Status: needs-triage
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
