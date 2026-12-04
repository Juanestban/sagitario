# 9. Modules and packages (F1)

Rationale: [ADR-0010](../adr/0010-modules-and-packages.md),
[ADR-0024](../adr/0024-modules-imports-and-visibility.md),
[ADR-0025](../adr/0025-single-pub-visibility.md), [ADR-0040](../adr/0040-nova-package-manager.md),
[ADR-0041](../adr/0041-dependencies-by-path.md), [ADR-0065](../adr/0065-module-directories.md),
[ADR-0111](../adr/0111-modules-as-rust.md).

## Packages

- A package is the unit of compilation and distribution. It is described by `Nova.toml` and
  built by Nova, the package manager ([reference](../nova.md)). Its root module `pkg` is
  `src/main.sag` for a program or `src/lib.sag` for a library (F3), and its other modules are
  those it declares with `mod`. A build script, `build.sag`, is the root of its own tree.
- A single program can also be built from its entry file without a package,
  `sag build dir/main.sag` (F1). The entry file is the root module, `pkg`, and its directory is
  the package root.
- A library needs no `main`; a function called `main` in it is an ordinary function (F3).

## Modules

```sag
// main.sag
mod net;            // net.sag or net/mod.sag
pub mod util;       // util.sag or util/mod.sag

mod tests {         // an inline module
  use super::*;

  fn check() {
    util::helper();
  }
}
```

- A module is declared in its parent with `mod name;`, whose items are in a file, or
  `mod name { items }`, inline, as in Rust. The root module, `pkg`, is the entry file: `main.sag`,
  `lib.sag`, `build.sag`, or the file given to `sag`.
- **Only the files that the tree of `mod` declarations reaches are compiled.** Any other `.sag`
  file is not part of the program, whatever paths name it: `use pkg::esp;` without `mod esp;` is
  `E0200`.
- A `mod` declaration is a module-level item: it takes a [visibility](#visibility-of-items) and
  `@cfg` (a module left out loads no file), and its name shares the module's namespace.

### Files

- The file of `mod name;` declared in the root or in a `mod.sag` is `name.sag`, or
  `name/mod.sag`, next to that file. Declared in another file, `parent.sag`, it is
  `parent/name.sag` or `parent/name/mod.sag`. A module of an inline `mod a { mod b; }` adds `a/`
  to the directory.
- A module with submodules can be `net.sag` next to the directory `net/`, or `net/mod.sag`; both
  files existing is an error (`E0209`), and neither is `E0210`.
- `mod` is a keyword: `mod.sag` is always the file of its directory's module.
- File and directory names must be identifiers and match the path exactly, also on
  case-insensitive file systems.
- Circular imports between modules of the same package are allowed (the whole package is
  analyzed together). Cycles between packages are not allowed.
- Items, imports and submodules share one namespace per module: a function or type cannot
  have the name of a submodule, and a name cannot be declared or imported twice (`E0201`).

## Paths

Paths are logical, never relative file paths. Their first segment is one of:

| Root | Refers to |
|---|---|
| `pkg` | The root of the current package (Rust's `crate`) |
| `self` | The current module |
| `super` | The parent module; it can repeat at the start: `super::super::x` |
| `std` | The standard library ([chapter 11](11-standard-library.md)) |
| A dependency's name | The root of that dependency of the current package (F3, [Nova](../nova.md#dependencies)) |
| A name in scope | An item, import or `mod` of the current module, such as an imported module |

An item or import of the current module hides a dependency with the same name. In a dependency,
`pkg` is the root of that dependency.

`pkg::a::b` follows the tree of `mod` declarations. Qualified paths can be written wherever a name
can: `pkg::util::format(x)`,
`geo::Point { x: 1, y: 2 }`, `const p: geo::Point = ...`, `shapes::Shape::Circle(r)` in a
pattern.

## Imports

```sag
use std::io;
use pkg::net::http::{Client, Request};
use pkg::util::format;
use pkg::geometry::{self, Point as P};
use super::shapes;
use shapes::*;
pub use http::Client as HttpClient;
```

- `use` brings a module, function, struct or enum into the current module under its last
  name, or under the name given with `as`. Inside braces, `self` names the module before the
  braces, and groups can nest: `use pkg::{a::B, c::{self, D}};`.
- A `use` path starts as any [path](#paths): `pkg`, `self`, `super`, `std`, a dependency, or a
  name in scope such as a module declared with `mod`.
- `use` declarations appear at module level, in any position, and apply to the whole module.
- An imported name shadows a prelude name, like a declared one. Importing a name that is
  already declared or imported in the module is an error; an import that is never used is a
  warning.
- **Re-exports.** `pub use path;`, and `pub(pkg) use`, `pub(super) use`, make the imported name a
  name of the module, which paths and other imports reach. A plain `use` is private: its name is
  seen by the module and its submodules. Re-exporting a name more widely than it is visible is
  `E0211`.
- **Globs.** `use path::*;` imports every name of the module at `path` that the importing module
  sees: its items, its re-exports, its submodules and its own globs (`use super::*;` in an inline
  `mod tests` sees the parent's private items). A name declared, imported by name or declared with
  `mod` in the module shadows a glob's. Two globs giving one name to different things is an error
  only where the name is used (`E0212`). A glob from which nothing is used is a warning.
- Not supported: importing the variants or functions of a type (`use Color::Red`,
  `use Color::*`) and `use` inside blocks.

## Prelude

Every module implicitly sees these names, without `use`:

| Kind | Names | Milestone |
|---|---|---|
| Types and variants | `Option`, `Some`, `None`, `Result`, `Ok`, `Err`, `String`, `StringBuilder` | F1 |
| Functions | `panic(message: String)` | F1 |
| Macros | `print!`, `println!`, `eprint!`, `eprintln!`, `format!` ([formatting macros](#formatting-macros)) | S4 |
| Types | `Error` (an interface) and `Error(message)` | F2 |
| Types | `List`, `Map`, `Iter`, `Entry`, `Ordering`; the interfaces `Eq`, `Ord`, `Hash` | F2 |
| Types | `HashSet` ([sets](02-types.md#sets-s2)) | S2 |
| Types | The interface `Drop` ([classes](04-classes.md#drop)) | S2 |
| Types | The interfaces `Iterable` and `FromIterator` ([iteration](05-interfaces-generics.md#iteration-and-collection)) | S2 |
| Functions | `min<T: Ord>(a, b)`, `max<T: Ord>(a, b)` ([order](05-interfaces-generics.md#equality-order-and-hashing-f2)) | S2 |
| Types | The interface `Display` ([format strings](02-types.md#string-f1)) | S2 |
| Types | The interfaces `From`, `Into`, `TryFrom`, `TryInto` ([conversions](05-interfaces-generics.md#conversions)) and `Default` ([defaults](05-interfaces-generics.md#defaults)) | S2 |
| Types | `Task` ([`async` and `await`](12-async.md)) | F8 |

- `print!` and `println!` write to stdout, `eprint!` and `eprintln!` to stderr (`println!` and
  `eprintln!` add a newline). If writing fails they **panic**, like Rust's. Code that must handle
  I/O errors uses the `std::io` functions, which return `Result<(), io::Error>`.
- The prelude cannot be extended by user code. A local declaration or an import with the same
  name shadows a prelude name.
- Part of the prelude is written in Sagitario (`Error` and the class behind `Error(...)`,
  `Ordering`, `Eq`, `Ord`, `Hash`, `Entry`, `Iter` and `Map`). The compiler embeds it as a module
  outside the package, whose public items every module sees, and compiles only the parts a
  program uses.

```sag
fn main() {
  println!("hello");
}
```

## Visibility of items

| Modifier | Visible in |
|---|---|
| (none) | The declaring module and its submodules |
| `pub(super)` | The parent module and its submodules |
| `pub(pkg)` | The whole package (Rust's `pub(crate)`) |
| `pub` | Everywhere its module is visible, other packages included |

- The modifiers apply to items, `mod` declarations and `use` declarations.
- As in Rust, a submodule sees the private items of all its ancestors: code in
  `net/http.sag` can call a private function of the root with `pkg::helper()` or
  `super::super::helper()`. A private item of `net/http.sag` is not visible in `net/mod.sag`.
- Using a name where it is not visible is `E0207`, also a private module on a path:
  `pkg::a::b`, with `mod b;` private in `a`, outside `a`. `pub(in path)` and `pub(self)` do not
  exist; `pub(crate)` is a syntax error that suggests `pub(pkg)`.
- Struct members follow their own rules (`pub`/`prv`, mandatory; a `prv` member is visible
  only inside its struct); enum variants have their enum's visibility. Class members follow
  [classes](04-classes.md).
- A `pub` item whose signature or fields mention a private type gets a warning: code elsewhere could receive values of a type it cannot name.

## Conditional compilation (S1)

Rationale: [ADR-0085](../adr/0085-conditional-compilation-and-std-time.md).

```sag
@cfg(windows)
extern "C" {
  fn GetCurrentProcessId() -> u32;
}

@cfg(unix)
extern "C" {
  fn getpid() -> c_int;
}

@cfg(any(target_os = "linux", target_os = "android"))
const CLOCK_MONOTONIC: c_int = 1;
@cfg(any(target_os = "macos", target_os = "ios"))
const CLOCK_MONOTONIC: c_int = 6;
```

- `@cfg(condition)`, as Rust's `#[cfg(...)]`, keeps an item only when its condition holds for
  the target being compiled: the one of `--target`, or the machine running the compiler.
- The conditions are a closed set (`E0105` lists them):

  | Condition | Holds on |
  |---|---|
  | `windows` | Windows |
  | `unix` | Linux, macOS, Android and iOS |
  | `target_os = "..."` | `"windows"`, `"linux"`, `"macos"`, `"android"` or `"ios"` |
  | `target_arch = "..."` | `"x86_64"`, `"aarch64"` or `"arm"` (32-bit ARM) |
  | `target_pointer_width = "..."` | `"32"` or `"64"` |
  | `all(c, ...)`, `any(c, ...)`, `not(c)` | every, one, or not the condition; `all()` holds and `any()` does not |

- It applies to module-level items: functions, structs, enums, unions, classes, interfaces,
  constants, statics, `use` declarations, `impl` blocks and `extern "C"` blocks, and to each
  function inside an `extern "C"` block. On a field or a method it is an error (`E0105`).
- An item has at most one `@cfg`; `all(...)` combines conditions.
- An item whose condition does not hold is parsed and left out before names are resolved: its
  syntax errors are reported, but its names and types are not checked, and a `use` left out
  loads no module. Two items may have the same name if their conditions exclude each other; if
  both hold, the name is repeated (`E0201`).
- `sag check --target` checks the program as that target sees it.

## Built-in macros (S4)

Rationale: [ADR-0103](../adr/0103-build-scripts-and-binding-generation.md) (Q723-Q726),
[ADR-0104](../adr/0104-include-str-as-a-macro.md).

```sag
include!(concat!(env!("OUT_DIR"), "/sdl.sag"));

const SHADER: String = include_str!("shaders/sprite.glsl");
const ICON: [u8; 1150] = include_bytes!("assets/icon.ico");

fn main() {
  println!("{}", concat!("built for ", env!("TARGET"), " with SDL ", 3));
}
```

Sagitario has Rust's built-in macros that read files and the environment when the program is
compiled, and those that format text ([below](#formatting-macros)). Each one is called as `name!(...)`, and its name has no path. Programs define their own with
[`macro_rules!`](#macro_rules); a call of any other `name!(...)` is an error (`E0346`).

- `include!(path);` is written where a module-level item may be, also after `@cfg`. It puts the
  items and imports of the file in the current module, as if written there; their errors are
  reported in that file. The file cannot call `include!` itself (`E0346`). Written as an
  expression, it is an error (`E0346`).
- `include_str!(path)` is a string literal with the text of the file, which must be UTF-8, and
  `include_bytes!(path)` an array literal `[u8; N]` with its bytes. Both are expressions, valid
  anywhere a literal is, also in constants.
- `concat!(a, b, ...)` is a string literal joining literals: strings, integers, floats (also
  negative), characters and `bool`s, and the macros among them. Anything else is `E0346`.
- `env!("NAME")` is a string literal with the value of the environment variable `NAME` of the
  compiler. A variable that is not set is an error (`E0346`); `env!("NAME", "message")` reports
  `message` instead. The language server, whose environment is not the one of the build, reads
  it as `""` and reports nothing, as rust-analyzer does; `sag check` and `sag build` report it.
- A path is a string literal, or a `concat!` and `env!` of them. A relative path starts from the
  directory of the source file that calls the macro; an embedded module of the standard library
  has none (`E0346`). A file that cannot be read is `E0335`, with the reason.
- The macros are expanded while the file is parsed, before names are resolved: what they give
  is a literal, or the items of a file.


### Formatting macros

Rationale: [ADR-0116](../adr/0116-printing-macros.md).

```sag
const name = "Ada";

println!("hello");
println!("{} is {}", name, 36);
println!("{name} has {count:>4} items, {:?}", Some(1), count = 3);
println!("{1} {0} {{braces}} {x:.2}", "a", "b", x = 3.14159);
eprintln!("warning: {}", name);
const label = format!("{}-{:03}", name, 7);
println!(f"{name.len()}");   // a format string of Sagitario, alone
```

`print!`, `println!`, `eprint!`, `eprintln!` and `format!` are Rust's. They are expressions;
`format!` gives a `String`, the others `()`.

- The first argument is a format string literal; the arguments follow, positional first, then
  named (`name = expr`). `println!()` and `eprintln!()` write only a newline; the others need a
  format string (`E0346`). Any other first argument is `E0346`, except that a format string
  `f"..."` or a template string may be the only argument (`E0007` if more follow).
- In the format string, `{}` is the next positional argument, `{0}` the argument at that
  position, and `{name}` the named argument `name`, or else the binding `name` in scope, which it
  captures. Each may have a specifier after `:`, the same as in format strings
  ([format specifiers](02-types.md#string-f1)): `{:>8.2}`, `{x:?}`, `{:#x}`. `{{` and `}}` are
  braces. Any other expression inside `{}` is `E0007`, with help to pass it as an argument.
- A position beyond the arguments, and an argument that is never used, are `E0007`.
- Each argument is evaluated once, in the order written, before anything is written, even when
  the format string uses it out of order or more than once. The text is written in a single call.

## `macro_rules!`

Rationale: [ADR-0117](../adr/0117-macro-rules.md).

```sag
macro_rules! square {
  ($x:expr) => { $x * $x };
}

macro_rules! list {
  () => { new List<i32>() };
  ($($x:expr),+ $(,)?) => { List::from([$($x),+]) };
}

@macro_export
macro_rules! area {
  ($side:expr) => { $crate::shapes::square($side) };
}

fn main() {
  println!("{} {:?}", square!(1 + 2), list![1, 2, 3]);   // 9 [1, 2, 3]
}
```

Programs define macros as Rust's declarative macros.

- `macro_rules! name { rule; ... }` holds one or more rules `(pattern) => { expansion }`; the
  braces of either may also be `()` or `[]`. It is written where an item or a statement may be,
  takes `@cfg` and `@macro_export` and no visibility. A built-in macro's name cannot be defined
  again. A macro without rules is `E0346`.
- A pattern is tokens to match, groups in `()`, `[]` or `{}`, fragments `$name:kind` and
  repetitions `$( ... ) sep op`, with `op` `*` (any number), `+` (at least one) or `?` (at most
  one) and an optional separator token. The fragments are `expr`, `ident`, `ty`, `literal`
  (also a negative number), `tt` (one token, or a group), `block`, `pat` and `path`. An unknown
  fragment, or a name twice in one pattern, is `E0346`.
- An expansion is tokens, in which `$name` writes what the fragment matched, `$( ... ) sep op`
  writes its contents once for each time the fragments inside it matched, with the separator
  between, and `$crate` is the package of the macro: `pkg` in its own package, its name in the
  others. A name that is not a fragment of the pattern, a fragment written inside fewer
  repetitions than in the pattern, and fragments of one repetition that matched a different
  number of times are `E0346`. An `expr` fragment stays one expression wherever it is written,
  as if in parentheses.
- A call `name!(...)`, `name![...]` or `name!{...}` tries the rules in order and expands to the
  first whose pattern matches all its arguments; none is `E0346`. Repetitions take as many
  matches as they can. The expansion is parsed in place of the call: as items where an item may
  be, as statements when the call is a whole statement (`name!(...);` or `name! { ... }`), and
  as one expression elsewhere. Macros may call macros, also themselves; 64 calls written as
  expressions inside one another, or 20000 expansions in a file, are `E0346`.
- A macro is seen after its definition, to the end of the block or module it is in, and in the
  modules declared with `mod` after it. Calling one it does not see is `E0346`.
- `@macro_export` makes the macro an item of the root of its package as well: other packages
  import it with `use geo::area;`, and its own modules with `use pkg::area;`, wherever it is
  defined. `use` puts it in scope from there on; `use geo::*` imports every macro `geo` exports.
- Macros are not hygienic: the names in an expansion mean what they mean where the macro is
  called.
