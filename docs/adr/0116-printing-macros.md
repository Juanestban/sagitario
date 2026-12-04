# 0116. Printing and formatting are macros, as Rust's

- Status: Accepted
- Date: 2026-12-04
- Supersedes in part: [ADR-0019](0019-prelude-and-printing.md) (the prelude functions `print`,
  `println`, `eprintln`)
- Refines: [ADR-0082](0082-format-strings.md) (format strings),
  [ADR-0103](0103-build-scripts-and-binding-generation.md) (built-in macros)

## Context

Printing was done by the prelude functions `print`, `println` and `eprintln`, which take one
`String`: values were formatted with a format string `f"..."` or a template string. Rust users
write `println!("{} {name:?}", value)`, whose format string names its arguments by position or by
name. Sagitario already has built-in macros (`include!`, `concat!`...), expanded while parsing.

## Decision

| # | Topic | Decision |
|---|---|---|
| Q818 | The macros | `print!`, `println!`, `eprint!`, `eprintln!` and `format!` are built-in macros, as Rust's: the first three write to stdout or stderr and panic if writing fails, `format!` gives the `String`. The prelude functions `print`, `println` and `eprintln` are removed; calling them is `E0200` with help that shows the macro. `eprint!` is new. |
| Q819 | Arguments | A format string literal, then positional arguments, then named ones (`name = expr`). `println!()` and `eprintln!()` write a newline. A format string `f"..."` or a template string may be the only argument, so that code with them migrates by adding `!`. Any other first argument, or none for the others, is `E0346`. |
| Q820 | Format string | `{}` is the next positional argument, `{0}` the one at that position, `{name}` the named argument, or else captures the binding `name`. A specifier follows `:`, as in format strings (ADR-0089). `{{` and `}}` are braces. Any other expression between braces, a position beyond the arguments and an unused argument are `E0007`. |
| Q821 | Evaluation | Each argument is evaluated once, in the order written, then the text is formatted and written in one call: an argument used out of order or twice is first bound to a hidden constant. |
| Q822 | Expansion | The parser expands the macros to the format string `f"..."` they stand for, given to a builtin that no source can name (its name ends in `!`). The lexer reads the string after `print!(`... as a format string whose braces may be empty or hold a position. |

## Alternatives considered

- **Keeping the functions next to the macros**: two ways to print; the macros are what Rust users
  look for, and the migration is mechanical.
- **Expressions inside `{}`, as in format strings**: `f"..."` already does that, and is accepted
  as the only argument; Rust's format string holds names only.
- **Macros as a general mechanism first**: `macro_rules!` comes next, but printing needs `{}`
  checked against the arguments, which declarative macros cannot do; Rust makes them built-in
  too.

## Consequences

- Every program changes: the repository was migrated by a script (a string literal keeps its
  text with braces doubled, an `f"..."` whose braces hold names becomes a format string, any
  other argument becomes `"{}", argument`).
- The language server completes the macros and documents them on hover; the VS Code extension
  highlights their names as macros and the `{}` of their format strings.
- `std::io::print` and the others, which return a `Result`, are unchanged.
