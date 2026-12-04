# 0118. The formatter, `sag fmt`, as rustfmt

- Status: Accepted
- Date: 2026-12-04

## Context

Rust has rustfmt: `cargo fmt` formats a package, `rustfmt --check` reports what is not formatted,
`rustfmt.toml` configures it, and rust-analyzer formats on save through it. Sagitario had no
formatter, so every file kept the style its author typed.

## Decision

| # | Topic | Decision |
|---|---|---|
| Q830 | Commands | `sag fmt [paths]` formats files, and the `.sag` files of directories (default `.`) but those under hidden directories, `target`, `build` and `node_modules`; `--check` prints the first lines that differ and exits with 1 instead of writing, `--stdout` prints the result, `--config-path <file>` chooses the configuration. `nova fmt` formats the package of the current directory. `sag lsp` answers `textDocument/formatting`. |
| Q831 | Configuration | `sagitariofmt.toml` or `.sagitariofmt.toml`, the nearest in the file's directory or above, with rustfmt's names: `max_width` (100), `hard_tabs` (false), `tab_spaces` (2, the style of Sagitario; rustfmt's is 4), `newline_style` (`Auto`, `Native`, `Unix`, `Windows`), `insert_final_newline` (true), `blank_lines_upper_bound` (1), `reorder_imports` (true), `reorder_modules` (true), `remove_nested_parens` (true), `trailing_comma` (`Vertical`, `Never`), `space_before_colon` (false), `space_after_colon` (true), `spaces_around_ranges` (false), `error_on_line_overflow` (false), `disable_all_formatting` (false) and `ignore` (paths). Its errors have the codes of `Nova.toml`; a key of rustfmt not supported yet is `N0008`. |
| Q832 | What changes | The spaces between the tokens of a line, the indentation (one level per open bracket, and one more on a line that continues a statement or holds the predicates of `where`), blank lines (at most `blank_lines_upper_bound`, none after `{` or before `}`), trailing whitespace, line endings and the final one. Line breaks are kept as written, but the `}` of a block written on several lines goes on a line of its own, and so does the `{` of an `if`, `while`, `for` or `match` whose condition takes several lines. Consecutive `use` and `mod name;` declarations are sorted, and the names in the braces of a `use` written on one line, `self` first. A list in `()` or `[]` written one element per line ends with a comma; one on a line ends without one. `((x))` becomes `(x)`. Comments stay where they are. |
| Q833 | Long lines | A line longer than `max_width` is broken as rustfmt breaks it: before the `&&` and `||` at the top of its expression (with the block that follows the condition); else, if it has two calls of a chain or more, before each `.call()`; else the outermost lists in `()` or `[]` and blocks in `{}` that open and close on it, one element or statement per line, the list ending with a comma. A list of one element that ends with a bracket leaves the breaking to the list inside it, so `f(g([` stay together. The new lines are broken again if they are still too long. Strings, comments and attributes are not broken. |
| Q834 | What stays | The rules of `macro_rules!` keep their spaces. Where a token's spaces depend on what it means and the tokens around do not say, as `<` and `>` of generics or of comparisons, the spaces written are kept. |
| Q835 | Safety | A file that does not lex is not formatted, and its errors are reported. The result must have the tokens intended, and parse with no more errors than the file: otherwise the file is left as it is and the formatter reports an internal error. |

## Alternatives considered

- **Printing the syntax tree, as rustfmt does**: it decides every line break, joining short
  lines too, but needs the tree to keep comments and every syntactic form to have a layout.
  Working on tokens keeps comments and every form of the language, and the edits are checked by
  lexing and parsing the result. Long lines are broken on the tokens too, from their brackets
  and operators; the options of rustfmt that tune it (`fn_call_width`, `chain_width`,
  `use_small_heuristics`...) are left for later.
- **4 spaces by default, as rustfmt**: the sources of Sagitario and its examples use 2.

## Consequences

- `sag fmt` keeps the line breaks the author chose and adds those that `max_width` needs; it
  does not join lines.
- VS Code formats Sagitario files with "Format Document" and `editor.formatOnSave`.
