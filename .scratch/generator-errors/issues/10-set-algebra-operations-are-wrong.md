# Several operations of the character-set algebra give wrong results

Status: needs-triage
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
