# Rules cannot name Unicode property classes

Status: needs-triage
Category: enhancement
Related: [01](01-code-points-beyond-latin1.md) (must be done first)

## Problem

Language specifications define identifiers with Unicode properties: ECMAScript with `ID_Start` / `ID_Continue`, Python and Rust with `XID_Start` / `XID_Continue`, C# with general categories (`Lu`, `Ll`, `Lt`, `Lm`, `Lo`, `Nl`, `Mn`, `Mc`, `Nd`, `Pc`, `Cf`). With code points ([01](01-code-points-beyond-latin1.md)), such a rule can only be written as a list of hundreds of `\u{...}` ranges. The predefined classes stay ASCII ([ADR 0004](../../../docs/adr/0004-predefined-classes-stay-ascii.md)): the Unicode classes must have their own syntax.

## Expected behavior

1. `\p{...}` matches the code points that have a property, `\P{...}` its complement over 0-0x10FFFF. Both are usable in and out of brackets (`[\p{L}\p{Nd}_]`).
2. Supported properties, at least those of UTS #18 RL1.2: General_Category (with its groupings: `L`, `LC`, `M`, `N`, `P`, `S`, `Z`, `C`), Script, Script_Extensions (`scx=`: the property contains the value), Alphabetic, Uppercase, Lowercase, White_Space, Noncharacter_Code_Point, Default_Ignorable_Code_Point, Any (`[\u{0}-\u{10FFFF}]`), ASCII, Assigned (`\P{Cn}`). Plus ID_Start, ID_Continue, XID_Start, XID_Continue (Level 2 in UTS #18, but what language specifications use).
3. Syntax of UTS #18: `\p{Name}` for a binary property, `\p{Name=Value}`, and `\p{Value}` for a General_Category or a Script value (`\p{Lu}`, `\p{Greek}`). Names and values follow the aliases of `PropertyAliases.txt` / `PropertyValueAliases.txt`, with loose matching (UAX #44 LM3: case, spaces, `-` and `_` ignored: `\p{Lu}`, `\p{uppercase letter}`, `\p{Uppercase_Letter}` are the same). An unknown name or value is a parse error.
4. The sets are generated from the Unicode Character Database (`UnicodeData.txt` or `DerivedGeneralCategory.txt`, `Scripts.txt`, `ScriptExtensions.txt`, `PropList.txt`, `DerivedCoreProperties.txt`, the alias files) as interval lists compiled into the generator. One Unicode version, documented (UTS #18 C0), with a script to regenerate the tables for a new version.
5. Tests: DFA-structure tests for a few properties, including a complement and a property combined with ASCII characters in brackets; a generated `std::u32string` lexer with an identifier rule `[\p{ID_Start}][\p{ID_Continue}]*` (or `\p{XID_Start}\p{XID_Continue}*`).

## Notes

- Out of scope: Block (optional in UTS #18), Age, the other properties of RL2.7, properties of strings (`\p{RGI_Emoji}`), wildcards in values (RL2.6).
- Large sets (`\p{L}` is several hundred intervals) make long chains of comparisons in the generated code: see the idea of a binary search or range table in [01](01-code-points-beyond-latin1.md). Measure the generated size of an identifier rule before deciding.
- The size of the tables in the generator library matters less, but check it.
- Keywords before a `\p{...}` identifier rule are where [keywords-table 01](../../keywords-table/issues/01-fold-keywords-into-host-rule.md) gains most: without the table, each keyword state carries a "rest of the identifier" transition on `\p{ID_Continue}`, hundreds of intervals. If keywords-table 01 is done, add a test: keywords and the host `\p{XID_Start}\p{XID_Continue}*`, with and without `%keywords_table`, same lexemes, and the generated size of both.
