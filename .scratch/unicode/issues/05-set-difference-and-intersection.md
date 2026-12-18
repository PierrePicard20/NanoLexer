# Character classes have no difference or intersection

Status: needs-triage
Category: enhancement
Related: [04](04-unicode-property-classes.md), [generator-errors 10](../../generator-errors/issues/10-set-algebra-operations-are-wrong.md) (fixed on 2026-12-19: the set operations are correct and their results canonical)

## Problem

A bracketed class is a union of characters, ranges and predefined classes (`l_charset` in `NanoLexer/NanoLexer.y`), or the complement of one (`[^...]`). "Letters except Greek" or "identifier characters that are also ASCII" cannot be written, except by listing the intervals by hand. With Unicode properties ([04](04-unicode-property-classes.md)) this becomes common: `[\p{L}--\p{Greek}]`, `[\p{ID_Continue}&&\p{ASCII}]`. UTS #18 RL1.3 requires both operations.

## Expected behavior

1. Inside brackets, `--` (difference) and `&&` (intersection) between classes, with the syntax of UTS #18: `[[a-z]--[aeiou]]`, `[\p{L}&&\p{ASCII}]`. Operands are bracketed classes (which become possible inside brackets) or predefined / property classes.
2. All operators have the same precedence and apply left to right (the illustrative grammar of UTS #18); brackets group.
3. A bare form whose meaning is unclear today (`[a-z--aeiou]`) is a parse error rather than a guess.
4. `[^...]` stays the complement of the whole class over 0-0x10FFFF.
5. The set algebra already has what is needed: `Set::intersectWith()` and `Set::reverse()` (`NanoLexer/LexerTreeNode.h`), the difference being `A && [^B]` (true here, since classes hold no strings). The result is a `MultiInterval`.
6. Tests: DFA-structure tests for difference, intersection, nesting, with a complement, and the parse errors of item 3.

## Notes

- Check the conflict with `-` inside brackets today: `set_char '-' set_char` is a range, and `-` alone may be a literal (`[+-]`). The lexer of the regex syntax must tell `--` from a range ending in `-`.
- A negated class inside brackets is already supported ([generator-errors 06](../../generator-errors/issues/06-negated-class-in-character-set-crashes.md), resolved: `charsetOf()` turns a `MultiAntiInterval` into explicit intervals). The operands of `--` and `&&` go through the same path.
- UTS #18 also has `||` (union) and `~~` (symmetric difference). Not required here; add them only if they cost nothing.
