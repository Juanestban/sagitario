# 0125. Struct patterns

- Status: Accepted
- Date: 2026-12-05
- Amends: the patterns of [ADR-0022](0022-enums-match-option-result.md) (decision 6), which left
  struct patterns post-MVP

## Context

`match` took apart variants with named fields (`Shape::Rect { w, h }`) but not structs: a
pattern `Point { x: 0, .. }` was reported as "`Point` is not a variant". Rust matches structs as
it matches variants, and game code matches small value types (points, keys, events) often.

## Decision

| # | Topic | Decision |
|---|---|---|
| Q867 | Syntax | `Path { field: pattern, field, .. }`, as the pattern of a variant with named fields, where `Path` names a struct, with its module path if needed. `field` is shorthand for `field: field`, and `..` ignores the fields not listed; without it every field is listed (`E0315`). It may appear wherever a pattern may: `match`, `if let`, `while let`, nested in other patterns and in `\|`. |
| Q868 | Types | The value has the type of that struct, with any type arguments (`E0300` otherwise); a generic struct takes them from the value. Each sub-pattern matches the field's type. A field that does not exist is `E0316`, one listed twice `E0201`. |
| Q869 | Privacy | As reading a field: a pattern outside the struct's own functions names only its `pub` fields (`E0205`); private fields can be left out with `..`. |
| Q870 | Exhaustiveness | A struct has one constructor, as a tuple: a struct pattern covers the values whose fields match the sub-patterns, and the fields left out are `_`. |
| Q871 | What stays out | Classes (`E0200`): they are references with an identity, tested with `is` and `as`. Unions (`E0320`), whose fields share their memory, and opaque C types, whose fields are unknown. Struct patterns in `const` and `var` declarations, which take names and tuple patterns ([03-memory](../spec/03-memory.md)), for a record of their own. |

## Alternatives considered

- **Classes too, as C#'s property patterns**: a pattern would read fields of an object that
  other references may change between the test and the arm, and would mix field patterns with
  inheritance in exhaustiveness. `is`, `as` and guards already cover it.
- **Struct patterns in declarations now** (`const Point { x, y } = p;`): useful, but the
  declarations' patterns are a desugaring of tuples today; they are a separate change.

## Consequences

- `docs/spec/06-control-flow.md` lists the pattern, and range patterns stay post-MVP.
- The editor needs nothing new: the pattern reuses the syntax and tokens of variant patterns.
