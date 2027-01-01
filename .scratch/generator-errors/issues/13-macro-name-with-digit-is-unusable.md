# A macro whose name contains a digit is accepted but cannot be used

Status: needs-triage
Category: bug

## Problem

The declaration of a macro accepts any identifier, but the regex scanner only recognizes `{[a-zA-Z][a-zA-Z_\-]*}` as a reference (`NanoLexer.l`): no digit, and no leading `_`. Conversely, it accepts `-`, which the declaration refuses.

```
Hex2 [0-9a-f]{2}
%%
{Hex2}+ %name x
```

`nanolex` reports `MacroDigit.nl(3): syntax error at row 1`, at the rule, with nothing about the name of the macro.

## To decide

- Accept digits and a leading `_` in a reference, as in an identifier. `{2}` and `{2,5}` stay repetitions, as they start with a digit.
- Or refuse the name at its declaration.

`docs/USER_DOCUMENTATION.md` (The description file) tells to name macros without digits: to be changed if it is fixed.
