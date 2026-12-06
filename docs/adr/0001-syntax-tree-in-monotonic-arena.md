# Syntax trees and character sets live in a per-generator monotonic arena, as raw pointers

The regular-expression syntax tree nodes (`BaseLexerTreeNode` and subclasses) and the character sets (`Set` and subclasses) are allocated in a `std::pmr::monotonic_buffer_resource` owned by each `LexerGenerator`, and are referenced only by raw pointers: no `shared_ptr` or `unique_ptr` on these types. Their destructors are never called; destroying the generator releases the arena's buffer, and that is all the cleanup there is. The reason is the Bison parser: a semantic value type is a union, and a union member cannot be a `shared_ptr` (its destructor is deleted in the union), which forced the parser to keep its nodes and sets on side stacks (`stackNodes`, `stackSet`) instead of the Bison stack. With raw pointers into an arena, the Bison union holds `BaseLexerTreeNode*` and `Set*` directly, and ownership is no longer spread over reference counts.

## Consequences

- Because no destructor runs, **every member of a node or a set must allocate from the arena** (`std::pmr` containers using the arena's allocator, pointers to other arena objects). A member allocating from the default heap leaks. A Debug test checks that building and destroying a generator leaves no heap block behind.
- There is **one arena per generator**. It also receives the intermediate sets created by set operations while the DFA is built in `generateLexer()`. They are never freed before the generator is destroyed: memory grows with the work done, which is negligible for the lexers this library builds, and it avoids lifetime rules between several arenas.
- The predefined character classes (word, digit, space...) and the empty and whole sets are immutable, function-local `static const` objects outside any arena, referenced as `const Set*`. They are constants shared by all generators, not mutable global data.
- `clone()` and the set operations take the destination arena explicitly.

## Considered options

- **`shared_ptr` with side stacks** (the previous design): works, but keeps parser state in globals next to the Bison stack and spreads ownership over reference counts.
- **Arena with explicit destructor calls** (the arena records each object and destroys them in reverse order before releasing the buffer): keeps ordinary `std::` members and the `shared_ptr`-based set algebra, but adds per-object bookkeeping. Rejected in favour of objects that need no destruction at all.
