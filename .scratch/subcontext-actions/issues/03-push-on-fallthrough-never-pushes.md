# A pushing rule of a pushed context never pushes when its match ends on a fallthrough

Status: needs-triage
Category: bug

## Problem

In a context other than the main context, a `%push` rule whose final DFA state still has outgoing transitions never pushes its context. Example: `a+ %push X` in a pushed context. After `a`, the DFA is in an accepting state that can still read more `a`s. When the next character is not `a`, the match of `a+` is final, but the generated code never calls `X()`. Its action, if it has one, runs without the push.

The push is only emitted when the transition reaches a final state with no outgoing transitions (`State::printAction`, push branch). That is the case for single-length patterns such as `/\*` or `\"`, which is why the existing lexers are not affected.

## Example

`NlFallthroughPush.nl`: a tag `<...>` whose content is a run of `@` followed by a name ended by `;`:

```
%%
\<          %push Tag
[a-z]+

%context Tag
@+          %push Name      { pushes++; }
\>          %pop

%context Name
[a-z]+
;           %pop
%%
    int pushes = 0;
```

Input `<@abc;>`.

- Expected: one lexeme `<@abc;>`. `Tag` matches `@`, pushes `Name`, which reads `abc;` and pops. `Tag` then reads `>` and pops. `pushes == 1`.
- Actual: `Tag` matches `@` and reads `a`, which ends the `@+` match. It runs `pushes++` but does not call `Name()`. It then retries `a` from its start state, finds no rule for it and fails. The lexeme is abandoned (`unknown_`) and `pushes == 1` even though nothing was pushed.

Generated `Tag()` (nanolex at the time this issue was filed): `Name()` is never called. The fallthrough of `state2` runs the action and goes back to `state0_noread` as for a plain rule:

```cpp
bool Tag(){
    int c = get(); if (c==Traits::eof()) return false;
state0_noread:
    switch (c){
    case '>': return true;
    case '@': goto state2;
    }
    return false;
state2:
    c = get(); if (c==Traits::eof()) return false;
    switch (c){
    case '@': goto state2;
    }
    { pushes++; goto state0_noread;}
}
```

With `@ %push Name` (single `@`) instead of `@+`, the transition on `@` reaches a final state with no outgoing transitions. `printAction` then emits `if (Name()){ pushes++; goto state0;} else return false;` and the input is lexed correctly.

## Cause

`NanoLexer/LexerBuilder.cpp`, end of `State::toCpp`, the accepting-state fallthrough (`if (getIdLexAccepted() >= 0)`): it only knows two cases. A pop rule gets `return true;`. Any other rule gets `goto state0;` / `goto state0_noread;`, preceded by its action when it has one. `pushCtx` (`m_mapPush`) is never looked up there, so a pushing rule is handled like a plain rule. `State::toDebugString` prints `else->s0` in that case too, so the DFA-structure tests do not show it.

## Notes

- Found while implementing [01-subcontext-actions-dropped](01-subcontext-actions-dropped.md), which only emits actions and leaves the rest of the context emitter unchanged.
- A fix must call the pushed context on that fallthrough. The character just read is not part of the match, so it must be given back before the call. The action then runs only on success, as in the push branch of `printAction`.
- Whether the main context has the same gap has not been checked.

## Comments
