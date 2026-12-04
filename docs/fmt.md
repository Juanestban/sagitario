# The formatter

`sag fmt` formats Sagitario code as rustfmt formats Rust
([ADR-0118](adr/0118-the-formatter.md)).

```sh
sag fmt                      # the .sag files of the current directory and below
sag fmt src/main.sag tests   # files, and the .sag files of directories
sag fmt --check              # print what differs and exit with 1, without writing
sag fmt --stdout main.sag    # print the result
sag fmt --config-path ci/sagitariofmt.toml
nova fmt                     # the package of the current directory (--check too)
```

Directories are searched for `.sag` files, but hidden ones and `target`, `build` and
`node_modules`. In VS Code, "Format Document" (`Shift+Alt+F`) formats through `sag lsp`; set
`"editor.formatOnSave": true` to format on save.

## What it does

- Indents one level per open bracket, and one more on a line that continues a statement
  (`.method()`, `&& condition`, after `=`) or holds the predicates of `where`.
- Writes the spaces between tokens as rustfmt: `a + b`, `f(x, y)`, `x: i32`, `-> T`,
  `Point { x: 1 }`, `use a::{b, c};`, `0..10`, `-x`, `*p`, `&x`.
- Keeps at most `blank_lines_upper_bound` blank lines in a row, and none after `{` or before
  `}`; removes trailing whitespace; ends the file with one line ending.
- Puts the `}` of a block written on several lines on a line of its own.
- Sorts consecutive `use` declarations and the names in their braces (`self` first), and
  consecutive `mod name;` declarations. A blank line or a comment starts another group.
- Ends a list written one element per line with a comma, and a list on one line without one.
- Writes `((x))` as `(x)`.
- Breaks the lines longer than `max_width` (100), as rustfmt: before the `&&` and `||` of a
  condition, then before each call of a chain (`.iter()`, `.map(...)`), then the outermost
  arguments, parameters, arrays, struct literals, `match` arms and blocks, one per line with a
  trailing comma, as many times as the new lines need:

  ```sagitario
  report(Diagnostic::error(
    codes::TOO_BIG,
    scaled.span(),
    "the window is wider than the screen",
  ));
  ```

It keeps the line breaks as written, and adds those that `max_width` needs: it does not join
lines. Strings, comments and attributes are not broken. Comments stay where they are, and the rules of `macro_rules!` keep their spaces. A file
with a lexical error, such as an unterminated string, is reported and left as it is.

## `sagitariofmt.toml`

The configuration is the nearest `sagitariofmt.toml` or `.sagitariofmt.toml` in the directory
of the file or above it, as `rustfmt.toml`. Its keys have rustfmt's names:

| Key | Default | Effect |
|---|---|---|
| `tab_spaces` | `2` | Spaces per level of indentation (rustfmt's default is 4) |
| `hard_tabs` | `false` | Indent with tabs |
| `newline_style` | `"Auto"` | `"Auto"` (those of the file), `"Native"`, `"Unix"` or `"Windows"` |
| `insert_final_newline` | `true` | End the file with a line ending |
| `blank_lines_upper_bound` | `1` | Blank lines kept in a row |
| `reorder_imports` | `true` | Sort `use` declarations and the names in their braces |
| `reorder_modules` | `true` | Sort `mod name;` declarations |
| `remove_nested_parens` | `true` | `((x))` becomes `(x)` |
| `trailing_comma` | `"Vertical"` | `"Vertical"`: lists one element per line end with a comma; `"Never"`: they do not |
| `space_before_colon` | `false` | `x : i32` |
| `space_after_colon` | `true` | `x: i32` |
| `spaces_around_ranges` | `false` | `0 .. 10` |
| `max_width` | `100` | The width of lines; longer ones are broken |
| `error_on_line_overflow` | `false` | Report the lines still longer than `max_width`, which could not be broken |
| `disable_all_formatting` | `false` | Leave the files as they are |
| `ignore` | `[]` | Files and directories not to format, relative to the configuration |

```toml
tab_spaces = 4
trailing_comma = "Never"
ignore = ["src/generated"]
```

An unknown key, a value of the wrong type or a table is an error, with the codes of `Nova.toml`
([errors](nova.md#errors)). The options of rustfmt that tune how lines are broken, such as
`fn_call_width`, `chain_width` or `use_small_heuristics`, are not there yet (`N0008`).
