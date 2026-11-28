# `%name` and `%ignored` on nanolex rules

Status: needs-triage
Category: enhancement

## Idea (from the triage of subcontext-actions 02)

Add two rule commands to nanolex:

- `%name <lexeme name>`: gives the lexeme its name (its element of the `Lexeme` enum). A lexeme name must not be a C++ keyword.
- `%ignored`: the lexeme is ignored; it has no name and no element in the `Lexeme` enum.

A rule cannot have both. A rule with neither gets a generated name.

Open points for triage: how this interacts with the current model where an action decides by returning or not (actions would contain either `return accepted` or nothing), with `%type` / `%default` / `<<EOF>>` / `<<UNKNOWN>>`, and with `%name X` already used in the definitions section for the lexer name.
