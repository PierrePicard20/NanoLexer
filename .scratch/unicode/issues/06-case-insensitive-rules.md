# Rules cannot match case-insensitively

Status: needs-triage
Category: enhancement
Related: [01](01-code-points-beyond-latin1.md)

## Problem

Some programming languages have case-insensitive keywords (SQL, Pascal, Fortran, Visual Basic, Ada). Today a description writes `[sS][eE][lL][eE][cC][tT]` for each keyword. UTS #18 RL1.5 describes case-insensitive matching on Unicode. Low priority: the languages concerned are almost all ASCII for their keywords.

## Expected behavior

1. A way to mark a rule, or a part of a rule, as case-insensitive. Syntax to decide: a per-rule flag (`addExpression` argument, a `nanolex` marker), an inline group `(?i:...)`, or a quoted form. Decide with the maintainer.
2. Matching uses Unicode simple case folding (`CaseFolding.txt`, status C and S): each literal character matches every code point with the same simple case folding (`k` matches `k`, `K` and U+212A KELVIN SIGN). Done at generation time, by widening each leaf's set: the automaton is unchanged in kind.
3. Classes: declare which ones are closed under case (UTS #18 requires the declaration). Proposed: ranges and literal characters in brackets are closed (`[a-e]` also matches `A`-`E`); predefined classes and Unicode properties are not.
4. Tests: DFA-structure tests for a keyword, a class and the Kelvin sign; a generated lexer with a case-insensitive keyword.

## Notes

- Full case folding (`ß` matching `SS`, UTS #18 RL2.4) is out of scope: it maps one character to several and changes the length of a match.
- Turkish dotted/dotless `i` (status T in `CaseFolding.txt`) is excluded.
- A case-insensitive rule matches several texts, so [keywords-table 01](../../keywords-table/issues/01-fold-keywords-into-host-rule.md) does not fold it into a host rule. Folding them is a possible follow-up, and not a matter of lowercasing the match before the lookup: with simple case folding the keyword `k` also matches U+212A KELVIN SIGN, which an ASCII table would miss.
