# Several operations of the character-set algebra give wrong results

Status: resolved
Category: bug
Related: [unicode 05](../../unicode/issues/05-set-difference-and-intersection.md) (set difference and intersection in classes: depends on this one)

## Problem

The character-set algebra (`Set` and its subclasses `EmptySet`, `WholeSet`, `Interval`, `MultiInterval`, `MultiAntiInterval`, `NanoLexer/LexerTreeNode.{h,cpp}`) computes wrong results for some combinations of operands. Found while implementing [unicode 01](../../unicode/issues/01-code-points-beyond-latin1.md); four are reproduced by tests of `tests/MultiAntiIntervalTestCase.cpp`, disabled (`DISABLED_`) until this issue is fixed:

| Operation | Example | Result | Expected | Test |
|---|---|---|---|---|
| `MultiAntiInterval::intersectWith(MultiInterval)` (`:1695`) | ¬[10-20] ∩ {[5-12],[30-35]} | empty | {[5-9],[30-35]} | `SetTests.MultiAntiIntervalIntersectionWithMultiInterval` |
| `MultiAntiInterval::intersectWith(MultiAntiInterval)` (`:1704`) | ¬[10-20] ∩ ¬[30-40] | ¬[10-20] | ¬{[10-20],[30-40]} | `SetTests.MultiAntiIntervalIntersectionWithMultiAntiInterval` |
| `MultiAntiInterval::unionWith(MultiAntiInterval)` (`:1734`) | ¬[10-20] ∪ ¬[15-30] | [21-30] | ¬[15-20] | `SetTests.MultiAntiIntervalUnionWithMultiAntiInterval` |
| `MultiInterval::substract(MultiInterval)` (`:1496`) | {[1-5]} − {[1-5],[7-9]} | [1-5] | empty | `SetTests.MultiIntervalSubstractMultiInterval` |

Causes:

- The three `MultiAntiInterval` cases combine the anti-set with each interval of the other operand one after the other (`res = res->intersectWith(interval)` or `res = res->unionWith(interval)`), instead of adding the intervals to the excluded ones or applying ¬A ∩ ¬B = ¬(A ∪ B) and ¬A ∪ ¬B = ¬(A ∩ B). With two disjoint intervals the intersection is empty after the second one.
- `MultiInterval::substract(MultiInterval)` uses `EmptySet` both as "no result yet" and as a real result: once the partial result becomes empty, the next interval starts again from scratch.

Found by reading, not tested yet: `MultiAntiInterval::intersectWith(WholeSet)` (`:1712`) returns the `WholeSet` instead of the anti-set itself.

The tests that pass show that the cases are not all wrong: `MultiInterval::intersectWith(MultiAntiInterval)`, `MultiAntiInterval::unionWith(MultiInterval)`, `MultiAntiInterval::substract(MultiInterval)`, and the existing interval tests.

## Impact

None on the generated lexers today: neither the DFA construction (`LexerBuilder.cpp`, which computes its alphabet classes from the interval bounds), nor `NanoLexer.cpp`, the parser or `nanolex` call these operations. Only the algebra itself and its tests do. They will be used by the set operators `--` and `&&` ([unicode 05](../../unicode/issues/05-set-difference-and-intersection.md)), which must not start before this issue is fixed.

## Expected behavior

1. **Review the whole algebra**, not only the four cases above: every operation of every class, with every class as the other operand.
   - Virtual operations: `intersectWith`, `unionWith`, `substract`, `reverse`, `operator==`, `clone`, for `EmptySet`, `WholeSet`, `Interval`, `MultiInterval`, `MultiAntiInterval` as `this` and as the argument (5 × 5 pairs for each binary operation).
   - Non-virtual helpers: `Interval::intersects`, `Interval::mergeWith`, `Interval::intersectWith/unionWith/substract(const Interval&)`, `MultiInterval::addInterval` (merging of adjacent and overlapping intervals), `MultiInterval::intersectWith/unionWith(const Interval&)`, `MultiAntiInterval::addInterval`, `MultiAntiInterval::intersectWith/unionWith(const Interval&)`, `MultiAntiInterval::toMultiInterval`, `Set::convertToInterval`.
   - Bounds: intervals touching 0 and `MAX_CHAR` (0x10FFFF), adjacent intervals (`[1-5]` and `[6-9]`), single characters, empty results, results covering every code point.
2. **Create all the tests needed** to cover point 1, in the existing set-algebra test files (`IntervalTestCase`, `MultiIntervalTestCase`, `MultiAntiIntervalTestCase`) or a new one listed in `SRCS` of `tests/CMakeLists.txt`. Compare the members of a result, not its representation: the same set can be a `MultiInterval` or a `MultiAntiInterval` (`membersOf()` / `expectedMembers()` in `MultiAntiIntervalTestCase.cpp` do it for 0-60; extend the range checked to the bounds of point 1). A table-driven test over all the pairs of classes, checking each result against a reference computed character by character, is the simplest way to cover the 5 × 5 pairs of each operation.
3. Fix every wrong operation found, and enable the four disabled tests.
4. Write down which operations rely on which invariants: is a `MultiInterval` always normalized (sorted, disjoint, not adjacent)? Can a result be an empty `MultiInterval` rather than the `EmptySet`? `operator==` compares representations (an `Interval` and a `MultiAntiInterval` holding the same characters are not equal): document it or fix it, and say which.
5. The generated lexers and debug strings of the existing tests do not change.

## Notes

- Results are never modified, and are allocated in the given arena or are the static `EmptySet` / `WholeSet` ([ADR 0001](../../../docs/adr/0001-syntax-tree-in-monotonic-arena.md)): a fix must keep it so.
- The method name `substract` is misspelled (subtract); renaming it is free (no users), but optional.

## Comments

> *This was generated by AI during triage.*

### Systematic check (2026-12-19)

`tests/SetAlgebraTestCase.cpp` (added to `SRCS`) checks the whole algebra against a reference computed character by character. A set only changes membership at the bounds of its intervals, so the test checks each bound, its neighbours, 0 and `MAX_CHAR` for the operands and the result, which covers every code point.

- `SetAlgebraBinary.Members/<op>_<A>_<B>`: `intersectWith`, `unionWith`, `substract` over 26 operands (`EmptySet`, `WholeSet`, 9 `Interval`, 6 `MultiInterval`, 9 `MultiAntiInterval`, including bounds 0 and `MAX_CHAR`, adjacent intervals, single characters, `[0-MAX]`): 2028 cases. They also check that no operand is modified.
- `SetAlgebraBinary.Invariants/...`: the representation of each result (normalized intervals, no empty `MultiInterval`, no `MultiAntiInterval` that excludes nothing or everything).
- `SetAlgebraUnary.{Reverse,Clone,EqualsItself}/<operand>`, `SetAlgebraEqualityIsSoundAndSymmetric`, `SetAlgebraEqualityOfSameMembers`.
- `SetAlgebraIntervalHelpers` (every pair of intervals whose bounds are in {0..6, MAX-2..MAX}), `SetAlgebraMultiIntervalHelpers` (every triple of them: `addInterval`, `intersectWith/unionWith(const Interval&)` of both multi classes, `toMultiInterval`), `SetAlgebraConvertToInterval`.

Result: 4139 tests, 423 fail. Wrong members (`Members`), by operation (`this` × argument):

| Operation | Failing cases | Symptom | Cause |
|---|---|---|---|
| `MultiAntiInterval::intersectWith(MultiAntiInterval)` | 81 / 81 | wrong set (e.g. ¬[10-20] ∩ ¬[10-20] = whole set) | known: combines the intervals one by one |
| `MultiAntiInterval::unionWith(MultiAntiInterval)` | 81 / 81 | wrong set (¬[10-20] ∪ ¬[10-20] = ∅) | known |
| `MultiAntiInterval::intersectWith(MultiInterval)` | 40 / 54 | ∅ as soon as the multi has several intervals | known |
| `MultiAntiInterval::intersectWith(WholeSet)` | 9 / 9 | `WholeSet` | known (found by reading) |
| `MultiInterval::substract(MultiInterval)` | 1 / 36 | {[1-5],[7-9]} − {[0-9],[21-MAX]} = {[1-5],[7-9]} | known: `EmptySet` as sentinel |
| `MultiAntiInterval::substract(MultiAntiInterval)` | 1 / 81 | ¬{[10-20],[30-40]} − ¬[10-20] = [10-20] | same: it ends in `MultiInterval::substract(MultiInterval)` |
| **`Interval::substract(MultiAntiInterval)`** | **45 / 81**: 29 return **null**, 16 **crash** (access violation) | new | `intersectWith(antiInterval, arena)` resolves to the non-virtual `Interval::intersectWith(const Interval&)`, which returns null when disjoint; `EmptySet::unionWith(nullptr)` returns null, then the next `res->unionWith` dereferences it |
| **`MultiInterval::substract(MultiAntiInterval)`** | **24 / 54**: 16 null, 7 crashes, 1 wrong (∅) | new | same, with `MultiInterval::intersectWith(const Interval&)` ("null if empty"), and the next item |
| **`MultiInterval::unionWith(EmptySet)`** | **6 / 6** | ∅ instead of the multi | new: falls through to the final `return EmptySet::get()` |

Every other pair gives the right members, and no operand is ever modified. These all pass: the non-virtual `Interval` helpers (`intersects`, `mergeWith`, `intersectWith/unionWith/substract`), `MultiInterval::addInterval` and `MultiInterval::intersectWith/unionWith(const Interval&)`, `MultiAntiInterval::addInterval`, `toMultiInterval`, `convertToInterval`, `clone`, and `reverse` (members).

Invariants (`Invariants`, `Reverse/I_0_MAX`, `SetAlgebraMultiIntervalHelpers`): no result is ever a non-normalized `MultiInterval` or an empty `MultiInterval`. But several results with the right members use a degenerate `MultiAntiInterval`:
- excluding nothing instead of `WholeSet`: `MultiAntiInterval::unionWith(Interval / MultiInterval)` and `Interval::unionWith(MultiAntiInterval)` when the union covers everything, and `MultiAntiInterval::intersectWith(MultiAntiInterval)`. `toCpp(..., false)` of such a set is `!()`, which is not valid C++. It cannot reach generated code today, but it will once `--` / `&&` exist.
- excluding `[0-MAX]` instead of `EmptySet`: `Interval::reverse` of `[0-MAX]`, `WholeSet::substract([0-MAX])`, `MultiAntiInterval::substract(Interval / MultiInterval)` when the result is empty.

`operator==`: sound (equal ⇒ same characters), symmetric and reflexive over all the operands. It compares representations: `SetAlgebraEqualityOfSameMembers` fails for every pair of different classes holding the same characters, except `Interval` / single-interval `MultiInterval`. That test encodes the "compare members" choice, which is still open (point 4): drop it or invert it if the decision is to document the representation comparison.

The new tests are left enabled (red) until this issue is fixed. The four `DISABLED_` tests of `MultiAntiIntervalTestCase.cpp` are covered by `Members` cases.

### Agent Brief

> *This was generated by AI during triage.*

**Category:** bug
**Summary:** Make every operation of the character-set algebra return the right characters, in a canonical form, without null results or crashes.

**Current behavior:**
The systematic check above (`SetAlgebraTestCase`, 423 failing tests out of 4139) shows:
- wrong members for `MultiAntiInterval::intersectWith` / `unionWith` with a `MultiAntiInterval`, `MultiAntiInterval::intersectWith` with a `MultiInterval` or the `WholeSet`, `MultiInterval::substract(MultiInterval)` (and `MultiAntiInterval::substract(MultiAntiInterval)`, which goes through it), `MultiInterval::unionWith(EmptySet)`;
- null results and access violations for `Interval::substract` and `MultiInterval::substract` with a `MultiAntiInterval`: they call the non-virtual `intersectWith(const Interval&)` overloads, which return null for an empty result, and then dereference that null;
- results with the right members in a degenerate form: a `MultiAntiInterval` excluding nothing (its `toCpp` is `!()`, invalid C++) instead of the `WholeSet`, or excluding `[0-MAX]` instead of the `EmptySet`.

**Desired behavior:**
- Every virtual operation (`intersectWith`, `unionWith`, `substract`, `reverse`) gives exactly the expected set of code points for every pair of classes (`EmptySet`, `WholeSet`, `Interval`, `MultiInterval`, `MultiAntiInterval`), including the bounds 0 and `MAX_CHAR`. It never returns null.
- A result is canonical with respect to emptiness and wholeness: an empty result is the `EmptySet`, a result holding every code point is the `WholeSet`. A `MultiInterval` is never empty, and its intervals are sorted, disjoint and not adjacent; the excluded intervals of a `MultiAntiInterval` are the same.
- Operands are never modified. Results are allocated in the given arena, or are one of the operands or the static `EmptySet` / `WholeSet` (ADR 0001).
- `operator==`: choose between comparing members and comparing representations, implement or document the choice, and record it in the issue and next to `Set` in `LexerTreeNode.h`. `SetAlgebraEqualityOfSameMembers` currently encodes the "members" choice: keep it if that is the decision, otherwise replace it with a test of the chosen behavior.
- The invariants each operation relies on (point 4 of the issue) are written down next to the class declarations.

**Key interfaces:**
- `RegularExpression::Set` and its subclasses: the virtual operations above, `operator==`, and the non-virtual helpers whose "null if empty" contract is the source of the crashes. The helpers' contracts may change, provided their callers are updated and `SetAlgebraIntervalHelpers` / `SetAlgebraMultiIntervalHelpers` keep passing, adapted to any new contract.
- The tests in `SetAlgebraTestCase` are the specification. Change a test only if it is itself wrong, or for the `operator==` decision, and say why.

**Acceptance criteria:**
- [x] Every test of `SetAlgebraTestCase` passes, with `SetAlgebraEqualityOfSameMembers` kept or replaced according to the `operator==` decision.
- [x] The four `DISABLED_` tests of `MultiAntiIntervalTestCase` are enabled and pass.
- [x] The whole test executable passes; the generated lexers and the debug strings of the existing tests are unchanged.
- [x] `ArenaLeakTestCase` still passes in Debug.
- [x] The `operator==` decision and the invariants are written down (header comments, and a note in this issue).

**Out of scope:**
- The set operators `--` and `&&` in the regex syntax (unicode 05).
- Renaming `substract` (optional, free to do but not required).
- Changing how `LexerBuilder` computes its alphabet classes.

Resolved on 2026-12-19.

- Every binary operation of every class (`intersectWith`, `unionWith`, `substract`, and the `const Interval&` overloads of `MultiAntiInterval`) goes through `Set::combine`, which computes the result on the normalized lists of member intervals and then builds a canonical set: `EmptySet` if the result is empty, `WholeSet` if it holds every code point, `Interval` for a single interval, otherwise whichever of `MultiInterval` or `MultiAntiInterval` needs fewer intervals. `reverse` keeps its representation (so `\S`, `\D`, `\W` are unchanged), except for the degenerate cases, which become `EmptySet` / `WholeSet`.
- `operator==` decision: it **compares the characters held** (`Set::sameMembers`), whatever the classes. Nothing in the generator uses it, and comparing members is the only definition consistent with canonical results that may change representation. `SetAlgebraEqualityOfSameMembers` is kept as it is.
- Invariants, written above `Set` in `LexerTreeNode.h`: results are never null; an empty result is the `EmptySet` and a whole result is the `WholeSet`; the intervals of a multi class are sorted, disjoint, not adjacent, and there is at least one. The operations do not rely on these invariants for their operands. The non-virtual helpers `Interval::intersectWith(const Interval&)` (whose return type is now `const Set*`) and `MultiInterval::intersectWith(const Interval&)` go through `combine` as well: they return the `EmptySet` instead of null.
- Tests: all of `SetAlgebraTestCase` passes, and the four formerly `DISABLED_` tests of `MultiAntiIntervalTestCase` are enabled and pass. The whole executable passes in Debug (4541 tests, `ArenaLeakTestCase` included) and Release, and the lexers generated by `testgen` and from `tests/nl/` are identical before and after.
- `substract` is not renamed.
