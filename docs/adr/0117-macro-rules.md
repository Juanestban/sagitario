# 0117. `macro_rules!`, as Rust's

- Status: Accepted
- Date: 2026-12-04
- Refines: [ADR-0103](0103-build-scripts-and-binding-generation.md) (built-in macros, which
  programs could not define), [ADR-0116](0116-printing-macros.md)

## Context

Sagitario had built-in macros only. Rust users write their own with `macro_rules!`: rules of
patterns over the tokens of the call and the tokens they expand to, with fragments, repetitions,
`$crate` and `#[macro_export]`.

## Decision

| # | Topic | Decision |
|---|---|---|
| Q823 | Definition | `macro_rules! name { (pattern) => { expansion }; ... }`, with `()`, `[]` or `{}` around the rules, the patterns and the expansions, where an item or a statement may be. It takes `@cfg` and `@macro_export`; built-in names cannot be defined again. `$` becomes a token. |
| Q824 | Patterns | Tokens, groups, fragments `$name:kind` with Rust's `expr`, `ident`, `ty`, `literal`, `tt`, `block`, `pat` and `path`, and repetitions `$( ... ) sep op` with `*`, `+` and `?`. Rules are tried in order; repetitions take as many matches as they can, without going back. |
| Q825 | Expansion | `$name`, `$( ... ) sep op` and `$crate`, as in Rust: `$crate` is `pkg` in the macro's package and the package's name in others. An `expr` fragment is put in parentheses when it has more than one token, so that it stays one expression. |
| Q826 | Where calls expand | The parser replaces the call's tokens with the expansion and goes on parsing: as items where an item may be, as statements when the call is a whole statement, in parentheses as an expression elsewhere. `name!()`, `name![]` and `name!{}` are the same call. Expansions written as expressions nest at most 64 deep (half of Rust's limit, for the parser's stack), and a file expands at most 20000 macros. |
| Q827 | Scope | Textual, as in Rust: from the definition to the end of the enclosing block or module, including the files of the modules declared after it with `mod`. |
| Q828 | `@macro_export` | The macro is also at the root of its package: `use dep::name;` imports it in other packages, `use pkg::name;` in its own, whatever the order of the files. When a file calls a macro it does not see and some package exports macros, the program is loaded a second time, with every exported macro known. |
| Q829 | Errors | Every error of a definition or a call is `E0346`, with the span of the token at fault. |

## Alternatives considered

- **Expanding after parsing, on the syntax tree**: Rust expands token trees too; replacing tokens
  lets a macro expand to several items or statements, and to other macros' definitions, without a
  pass over the tree.
- **Hygiene**: Rust's macros do not capture the caller's local names. Here the names of an
  expansion mean what they mean where the macro is called, as in C; hygiene can be added later
  without changing correct programs.
- **Paths to macros (`geo::area!(...)`)**: left out; `use` imports them.
- **Procedural macros**: they need a compiler that runs Sagitario code while compiling.

## Consequences

- Errors inside an expansion point at the tokens of the macro, or of the call's arguments.
- The language server colors the calls and `macro_rules!`, and completes `macro_rules!`; it does
  not complete the names of the macros a program defines yet.
