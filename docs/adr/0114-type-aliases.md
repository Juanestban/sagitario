# 0114. Type aliases

- Status: Accepted
- Date: 2026-12-04

## Context

Long types are repeated in signatures (`Map<String, List<i32>>`, `Result<i32, String>`), and C
bindings want names for the types of a header. Rust names them with `type Name = Type;`.
Sagitario had no way to name a type other than declaring a new one.

## Decision

| # | Topic | Decision |
|---|---|---|
| Q808 | Syntax | `[visibility] type Name<T, U> = Type;` at module level, as Rust's. `type` is a contextual keyword, as `union` (docs/spec/10-ffi.md#unions): a keyword only before the name of an alias, so programs using `type` as a name keep compiling. The type parameters take no bounds (`E0100`): an alias checks nothing, and Rust ignores the bounds of aliases too. |
| Q809 | Meaning | An alias is transparent: the alias and its type are the same type everywhere, as in Rust, and the generated C never sees the alias. Type parameters are replaced by the arguments; the wrong number of arguments is `E0318`. An alias may name other aliases, but no cycle (`E0347`), reported once on the alias that starts it. Errors in the type of an alias are reported once, where it is declared, even when nothing uses it. |
| Q810 | Uses | An alias names a type where a type is written: signatures, fields, bindings, type arguments, casts, and the bounds of type parameters. In expressions (`Alias::function()`, `Alias { ... }`), it is an error (`E0200`) with the help to write the type: reaching a type's functions through an alias, with its type arguments, can come later as its own decision. |
| Q811 | Tools | `sag check --dump=ast` and `--dump=resolve` show aliases (`Alias`, `alias N`); the language server shows `type Name<T> = Type` with its `///` documentation on hover, goes to its definition, lists it among the symbols of a document and in completion, and colors it as a type. The VS Code grammar highlights `type Name`, and the snippet `type` writes one. |

## Alternatives considered

- **A distinct type (a newtype)**: incompatible with the type it names, and needing conversions;
  a struct of one field already does it.
- **`type` as a reserved keyword**: Rust's choice, but it would break programs using `type` as a
  name, which the contextual keyword avoids.
- **Aliases in expressions**: needed for `Alias::new()`, but they raise how the arguments of a
  generic alias reach the type's functions; left for later.

## Consequences

- Signatures can name their types once and share them through `use`.
- Associated types in interfaces (`type Item;`) are not part of this decision.
