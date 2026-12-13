# Copying a `*` expression shares its content: `(a*b){2}` accepts `ab`

Status: needs-triage
Category: bug

## Problem

`StarNode::clone()` does not copy its child, unlike all the other nodes:

```cpp
return arena.make<StarNode>(arena, m_pChild);
```

The copies then share the same leaves. Each leaf holds its set of next positions, so the positions that follow one copy are added to the other: the automaton accepts texts that the rules do not match, without any error.

A tree is copied for each reference to a macro and for each repetition `{n}`, `{n,}`, `{n,m}`. The bug needs a `*` in the copied part.

## Reproduction

Run on 2026-12-13 with the Release `nanolex`, on branch `trailing-context`. The bug is older than this branch: `clone()` already shared the child before the trees moved to the arena (75c596f).

**Repetition**, in a single rule:

```
%%
(a*b){2}
```

| Input | Expected | Result |
|---|---|---|
| `aabab` | `aabab` | `aabab` |
| `ab` | unknown text | accepted as the rule |

**Macro** used in two contexts:

```
M a*
%%
{M}b
\( %push P
%context P
{M}c %pop
```

| Input | Expected | Result |
|---|---|---|
| `(aac` | `(aac` | `(aac` |
| `(aabc` | not matched: `b` is not in a rule of `P` | accepted as one lexeme `(aabc` |

With `M a+`, the second automaton is right: `PlusNode::clone()` copies its child.

## Notes for triage

- Fix: `m_pChild->clone(arena)`, as in `PlusNode::clone()` and `OptionNode::clone()`.
- Regression tests: the debug string of `(a*b){2}` equals the one of `a*ba*b`, and a macro with `*` gives the same automata as its content written in each rule, in one context and in two.
- Related: [04](04-expression-trees-shared-between-generators.md), on trees shared between generators.
