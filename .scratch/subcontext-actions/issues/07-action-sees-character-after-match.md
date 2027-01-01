# The action of a pushed context may see the character after its match

Status: needs-triage
Category: bug
Related: [01](01-subcontext-actions-dropped.md)

## Problem

In a pushed context, when the end of a match is found by reading one more character, the action of the rule runs before this character is given back. `getMatchString()` and `getMatchLength()` then include it. When the match ends without reading further, they do not. [01](01-subcontext-actions-dropped.md) says that they stop at the end of the current match.

Found while writing `example/json`: collecting the pieces of a string from the actions gave shifted text.

## Example

```
%%
\"          %push String    %name text
%context String
\"          %pop
[^"\\]+                    { ... getMatchString() ... }
\\.                        { ... getMatchString() ... }
```

On `"ab"`, the action of `[^"\\]+` sees `"ab"`, closing quote included, instead of `"ab`. The generated code is:

```cpp
_nl_state1_matched:
    { value += matched(); if (_nl_c!=_nl_eofValue) _nl_unget(); goto _nl_state0;}
```

On `"\n"`, the action of `\\.` sees `"\n`, without the quote: nothing was read after the match.

## To decide

- Give the character back before the action, as is done for a trailing context. The comments on `getEndLocation()`, `less()` and `get()`, which are forbidden in these actions for this reason, should then be reviewed.
- Or keep the behavior. `docs/USER_DOCUMENTATION.md` (Actions of a pushed context) describes it, and is to be changed if it is fixed.
