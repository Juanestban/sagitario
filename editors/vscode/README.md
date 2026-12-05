# Sagitario for Visual Studio Code

Support for the [Sagitario](https://github.com/Juanestban/sagitario) programming language:

- The language server (`sag lsp`): the errors and warnings of `sag check` while typing; hover
  with the signature of what is under the cursor (functions, methods, C functions of `extern`
  blocks and of `bindgen`, builtins, fields, variants, bindings) and its documentation, the `///`
  comments of the program and of the standard library; signature help inside calls, with the
  parameter at the cursor; go to definition (`F12` or `Ctrl+Click`, also on the modules of
  `use`, of paths and of `mod name;`, which opens its file); a hint on a file that no `mod`
  declaration reaches, which fades the whole file as code the compiler does not see, and completion of the files of the directory after `mod `; inlay hints with the
  inferred types of bindings and of closure parameters written without one; completion of the
  variables of `env!("`, `OUT_DIR` included; packages analysed as Nova builds them, with their
  dependencies, `bindgen` in `build.sag` and the files the build scripts write; completion of members after `.`, with signatures and documentation, after
  any expression (chains of calls such as `words.first().unwrap().`, calls of the standard
  library and of C, generic methods with their type arguments, also while the line does not
  compile): the methods of numbers, text, characters, lists, arrays, slices, maps, sets,
  iterators, pointers, `CString`, `Option` and `Result` (`unwrap`, `expect`, `map`...), the fields
  and methods of the program's types, `into` and `try_into` on every value after them, and the
  indices of a tuple's elements; of items after `::` (`MIN` and `MAX` after an integer type, the functions of `std::mem` and `std::hint`, the C types of `std::ffi` (`c_int`, `c_char`...) with what each stands for, `exit` and `abort` after `std::process::`, `CString::new`, `List::from`, `Atomic::new`, the variants of an enum with their fields, the constants of a type and the static functions of its interfaces after `Type::` and `Self::`, those of a type parameter's bounds after `T::`, and `default`, `from` and `try_from` after the types of numbers, `char` and `String`), of attributes after
  `@` (`@any_thread`, `@cfg`, `@decorator`, `@default`, `@export`, `@link_name`, `@repr`, `@thread_local`, and the decorators the module sees), of their representations after `@repr(` and
  of the conditions of `@cfg(`, of names
  (module-level constants and statics with their types, the builtins, `assert` and `assert_eq` among them, and the built-in macros `include!`, `include_str!`, `include_bytes!`, `concat!`, `env!`, `print!`, `println!`, `eprint!`, `eprintln!`, `format!` and `macro_rules!`) and of types, the outline of a document (`Ctrl+Shift+O`), the constants of types included, and the colors of modules, functions,
  types and constants in paths, and of the macros with their `!`, built in or defined with `macro_rules!`, as rust-analyzer's `macro` tokens (semantic tokens). Inside the braces of format strings, as rust-analyzer does
  in Rust's, it also colors the variables, parameters, fields, methods and functions.
- Formatting as `sag fmt`, the formatter of Sagitario, does it, with the nearest
  `sagitariofmt.toml` (Format Document, `Shift+Alt+F`; set `"editor.formatOnSave": true` to
  format on save), as rust-analyzer formats with rustfmt.
- Syntax highlighting of `.sag` files: keywords, types, operators (the bitwise ones and shifts
  too, and the `...` of variadic C functions), the macros (`include_str!`, `println!`... and those of `macro_rules!`, whose `$name:kind` fragments are highlighted too) with the `{}` of the format strings of `println!`, `format!` and the others, numbers with their suffixes, the indices of tuples' elements (`pair.0`) and the names a tuple pattern declares
  (`const (q, r) = ...`), characters,
  strings, format strings `f"...{expr}..."` with their specifiers (`{x:>8.2}`, and the bindings of `{x:>width$}`) and template strings with their interpolations,
  whose expressions are highlighted as code and whose braces as punctuation, nested block
  comments, documentation comments, attributes and decorators with their paths (`@editor::property("Speed")`), type aliases (`type Name = ...`) `pro` before the members of classes, and `is` after
  a value (`component is Rigidbody`).
- An icon for `.sag` files in the explorer and the tabs.
- Commenting with `Ctrl+/`, matching and auto-closing brackets and quotes, and folding.
- Snippets: `main`, `mainr`, `asyncmain`, `asyncfn`, `fn`, `pfn`, `profn` (a `pro` method), `static`, `staticvar`, `typeconst`,
  `threadlocal`, `cfg`, `type` (a type alias), `struct`, `class`, `enum`, `interface`, `implfor`, `match`, `iflet`, `whilelet`, `for`,
  `forin`, `fortuple`, `consttuple`, `assert`, `asserteq`, `if`, `ifelse`, `println`, `macro_rules`, `fstr` (a format string), `use`, `mod` (a module declaration) and `modb` (an inline module with `use super::*;`); for operators and text, `impleq`, `implord`, `impldisplay`, `implop` (`+`, `-`, `*`,
  `/`, `%`) and `implneg`; for classes, `ifas` (an instance as a subclass, with `as`) and `decorator` (a function decorating fields); for conversions, defaults, indexing and iteration, `implfrom`, `impltryfrom`, `impldefault`, `default` (a struct with `@default`), `implindex`, `impliterable`, `implfromiter` and `impldrop`; for streams, `implread` and `implwrite`; for build scripts, `buildscript` (a `build.sag` with the `nova::` directives) and `bindgen` (the bindings of a C header); and for the FFI, `extern` (a block of C functions), `externvariadic` (a variadic C function), `externstatic` (a global variable of C), `linkname` (a C function under a name of its own), `externfn`, `anythread` (an `extern "C"` function C calls from its own threads),
  `export`, `reprc`, `repralign` (a struct aligned to N bytes, as a uniform block), `reprpacked`, `opaque` (an opaque C type), `union`, `reprenum`, `cfn`, `unsafe`, `cstring` and `library` (a function
  loaded from a dynamic library).

## The language server

The extension starts `sag lsp`, with the `sag` of the same version of Sagitario. Install it with
one command:

```sh
curl -fsSL https://github.com/Juanestban/sagitario/releases/latest/download/install.sh | sh   # Linux and macOS
```

```powershell
irm https://github.com/Juanestban/sagitario/releases/latest/download/install.ps1 | iex         # Windows
```

The extension finds it in `~/.sagitario/bin` (`%USERPROFILE%\.sagitario\bin` on Windows) without
settings, also before the editor sees the new `PATH`; `bootstrap/build.sh --install` and
`build.ps1 --install` put a build from source there too. Otherwise it runs `sag` on `PATH`, or the
executable that `sagitario.server.path` names. After `nova update self`,
`Sagitario: Restart the language server` starts the new `sag`. Without the server, highlighting,
snippets and the icon keep working (docs/adr/0058-language-server.md).

The file icon is shown by file icon themes that leave unknown files to the languages, such as
the default Seti theme. Themes with their own icon for every file keep theirs. Material Icon
Theme takes an icon of another extension through a path from its `dist` folder, which names the
installed version of this one (here 0.9.0):

```json
"material-icon-theme.files.associations": {
  "*.sag": "../../sagitario.sagitario-0.9.0/icons/sag-file"
}
```

Highlighting tells names apart by their form, as most grammars do:
`snake_case` names are bindings, parameters and fields, `PascalCase` names are types and
variants, `SCREAMING_SNAKE_CASE` names are constants, and a name before `(` is a function.

## Building and installing

Each [release of Sagitario](https://github.com/Juanestban/sagitario/releases) has its
`sagitario.vsix`, with its version: install it with `code --install-extension sagitario.vsix`. To
build it from this directory:

```sh
npm ci
npm run package                           # writes sagitario.vsix
code --install-extension sagitario.vsix
```

From the root of the repository, one command does the three steps (`npm ci` only when
`node_modules` is missing) and replaces the installed extension; then reload the windows of VS
Code:

```sh
sag run tools/vscode.sag                          # --no-install only packages it
sag run tools/vscode.sag -- --code code-insiders  # another VS Code
```

## License

Licensed under either of MIT or Apache-2.0, at your option, as the rest of the repository
(`LICENSE-MIT` and `LICENSE-APACHE` at its root).
