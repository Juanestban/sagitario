# Changelog

All notable changes to Sagitario: the language, the compiler `sag`, the package manager Nova,
the language server and the VS Code extension, which share one version. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow
[Semantic Versioning](https://semver.org/) (before 1.0, a minor version may break programs).

Released versions are the tags `vX.Y.Z`, published as GitHub Releases. Versions written in the
sources but never tagged (0.11.0, 0.18.0, 0.19.0, 0.21.0, 0.23.0) are part of the release that
followed them.

## [Unreleased]

The sources say 1.3.2.

### Added

- `sag` links LLVM 23 statically, with all of its targets, for the backend that replaces C
  ([ADR-0130](docs/adr/0130-an-llvm-backend.md)): LLVM is the submodule `llvm-project`, and the
  bootstrap downloads the archive CI built of it for the host, checked against `tools/llvm.lock`,
  or builds it from the submodule with `--build-llvm`
  ([ADR-0131](docs/adr/0131-llvm-in-the-toolchain.md)). `sag version --verbose` prints the version
  of the LLVM linked, as `rustc -vV`.

- Struct patterns, as Rust's: `Point { x: 0, y, .. }` in `match`, `if let` and `while let`
  ([ADR-0125](docs/adr/0125-struct-patterns.md)).
- Package names with `-`, as Cargo's: `nova new luna-engine`, imported as `luna_engine`
  ([ADR-0124](docs/adr/0124-package-names-with-hyphens.md)).
- `pro` members of classes, as C#'s `protected`: visible in the class and its subclasses
  ([ADR-0122](docs/adr/0122-callbacks-protected-simd-and-packages.md)).
- `@any_thread` on an `extern "C" fn` that C calls from threads of its own; only those make the
  reference counts atomic, and the other callbacks check that they run on the thread of `main`.
- `std::simd`: `f32x4`, `f32x8`, `f64x2`, `f64x4`, `i32x4`, `i32x8`, `u32x4` and `u32x8`, with
  operators lane by lane, as Rust's.
- Sandboxed packages: `sandbox = true` in `[package]` or `nova build --sandbox`, with `--trust`
  for the engine, forbid `unsafe`, C and the modules of `std` that leave the program (`E0213`).
- `nova package --target <target>`: a signed APK for Android, or a signed `.app` for iOS.
- Plugins: `[lib] outputs = ["plugin"]` builds a library that a program with
  `plugin-host = true` loads and shares its runtime, statics, classes and `TypeId`s with, for
  reloading a game while it runs; `reflect::class_of` and `reflect::fields` describe any instance
  and carry its state ([ADR-0123](docs/adr/0123-plugins.md)).
- Decorators, as TypeScript's: a function marked `@decorator` receives a `reflect::Class`,
  `reflect::Field` or `reflect::Method` and the arguments of `@name(...)`, before `main`;
  `std::reflect::get` and `set` read and write the decorated fields
  ([ADR-0121](docs/adr/0121-decorators-and-cpp-sources.md)).
- Nova compiles C++ sources (`.cpp`, `.cc`, `.cxx`) as C++20 and links the standard library of
  C++.
- `value is Class` and `value as Class` test the class of an instance or an interface value, as
  C#'s, also with a type parameter; `std::any::TypeId::of<T>()` is the identity of a type, a key
  of `Map`s ([ADR-0120](docs/adr/0120-engine-language-features.md)).
- `mem::into_raw`, `mem::from_raw` and `mem::borrow_raw` pass class instances to C as
  `void *user_data`, as Rust's `Rc::into_raw`.
- `@repr(C, packed)` and `@repr(C, align(N))`; `bindgen` writes them for packed and aligned C
  structs, such as the uniform blocks of `sokol-shdc`, and declares `static inline` functions
  through C wrappers with `wrap_static_fns(true)`.
- `task::run_until_stalled()` runs the tasks that can go on without waiting, once per frame of a
  game loop.
- Nova compiles Objective-C sources (`.m` in `sources` of `[link]` or `nova::link-source=`) and
  links Apple frameworks (`frameworks` of `[link]`, `nova::link-framework=`) on macOS and iOS,
  and build scripts pass arguments to the linker with `nova::link-arg=`; `sag` takes
  `--link-framework` and `--link-arg`
  ([ADR-0119](docs/adr/0119-linking-for-apple-and-raw-arguments.md)).
- Fields of `@repr(C)` structs and unions may be arrays of arrays, as C's `float m[4][4]`.
- The formatter, as rustfmt: `sag fmt [paths]` with `--check`, `--stdout` and `--config-path`,
  `nova fmt`, and formatting in the language server (`textDocument/formatting`, so VS Code
  formats on save). It indents by brackets, spaces tokens, limits blank lines, ends files with
  a line ending, sorts `use` and `mod` declarations, adds trailing commas to vertical lists and
  removes nested parentheses, and breaks the lines longer than `max_width` as rustfmt (at `&&`
  and `||`, chains of calls, then arguments, arrays, struct literals and blocks), keeping
  comments. `sagitariofmt.toml` configures it with rustfmt's keys: `max_width`, `tab_spaces`,
  `hard_tabs`, `newline_style`, `insert_final_newline`, `blank_lines_upper_bound`,
  `reorder_imports`, `trailing_comma`, `ignore`... ([ADR-0118](docs/adr/0118-the-formatter.md), [docs/fmt.md](docs/fmt.md)).
- Macros defined by programs, as Rust's `macro_rules!`: rules with the fragments `expr`, `ident`,
  `ty`, `literal`, `tt`, `block`, `pat` and `path`, repetitions `$(...),*`, `+` and `?`,
  recursion, calls with `()`, `[]` and `{}` as expressions, statements and items, textual scope
  into the modules declared after them, and `@macro_export`, which `use geo::name;` and
  `use pkg::name;` import, with `$crate`. `$` is a token. The VS Code extension highlights them
  and has the snippet `macro_rules` ([ADR-0117](docs/adr/0117-macro-rules.md)).
- The formatting macros of Rust: `print!`, `println!`, `eprint!`, `eprintln!` and `format!`, with
  `{}`, positions `{0}`, named arguments and captured bindings `{name}`, specifiers `{:>8.2}` and
  `{{ }}`; each argument is evaluated once, in order. A format string `f"..."` or a template string
  may be their only argument. `eprint!` is new. The VS Code extension highlights the `{}` of their
  format strings ([ADR-0116](docs/adr/0116-printing-macros.md)).
- Packages with a library and several programs, as Cargo's: `src/lib.sag` together with
  `src/main.sag`, `src/bin/<name>.sag` and `src/bin/<name>/main.sag`, whose programs use the library
  by the package's name; `[lib]` (`path`, `outputs`) and `[[bin]]` (`name`, `path`) in `Nova.toml`,
  whose TOML now has arrays of tables; and `--bin <name>` for `nova build`, `run` and `check`. The
  language server analyses each file with the library or the program that reaches it
  ([ADR-0115](docs/adr/0115-libraries-and-binaries.md)).
- Type aliases, as Rust's: `pub type Meters = f64;`, `type Pair<T> = (T, T);`, the same type as
  the one they name, imported with `use` and documented with `///`; `type` is a keyword only
  before the name of one. The language server shows them on hover, and the VS Code extension
  highlights them and has the snippet `type` ([ADR-0114](docs/adr/0114-type-aliases.md)).
- The language server fades a file that no `mod` declaration reaches, as rust-analyzer fades
  code the compiler does not see, and completes the C types of `std::ffi` (`c_int`, `c_char`...)
  and `CString` after `std::ffi::`, with what each stands for
  ([ADR-0113](docs/adr/0113-the-editor-catches-up.md)).
- Inlay hints in the language server, as rust-analyzer's: the inferred type after each binding
  written without one (`const`, `var`, `for`, the bindings of patterns) and after each parameter
  of a closure without one; and, inside `env!("`, completion of `OUT_DIR` and of the variables of
  the environment ([ADR-0112](docs/adr/0112-language-server-packages-and-inlay-hints.md)).

- `@link_name("symbol")` on the functions and globals of `extern "C"` blocks, as Rust's
  `#[link_name]`: Sagitario code calls them by the declared name and the linker sees the symbol,
  which may hold `$` for Apple's variants of its C library (`readdir$INODE64`)
  ([ADR-0108](docs/adr/0108-link-names.md)). The VS Code extension completes it after `@` and has
  the snippet `linkname`.
- Signature help in the language server: inside a call, the signature of the function, C function,
  builtin or method, its documentation and the parameter at the cursor
  ([ADR-0109](docs/adr/0109-language-server-members.md)).
- Hover and completion show documentation: the `///` comments of the program and of the standard
  library, and that of the compiler's builtin methods, static functions and builtins. Hover shows
  the signatures of methods, C functions and builtins, fields and variants as declared.
- Completion after `CString::`, `List::`, `Atomic::` and the static functions of builtin types,
  with their signatures, and of variants with their fields.

### Changed

- In programs using threads, only `Send` objects (and those of `std::thread`, `std::sync`,
  `std::task` and `std::sys`) count atomically, as Rust's `Arc`; the rest count plainly, as `Rc`
  ([ADR-0128](docs/adr/0128-counts-by-object.md)).
- `TypeId` is made of the names of types with their packages, and `is` and `as` read the class an
  instance points to: both agree across a program and its plugins. Instances are one pointer
  larger ([ADR-0123](docs/adr/0123-plugins.md)).
- Using an `extern "C" fn` as a value no longer makes the reference counts atomic unless it is
  marked `@any_thread`: sokol's callbacks keep plain counts, about twice as fast in a frame, and
  a callback that C calls from another thread panics with a message that names the attribute
  ([ADR-0122](docs/adr/0122-callbacks-protected-simd-and-packages.md)).
- **Breaking:** the prelude functions `print`, `println` and `eprintln` are now the macros
  `print!`, `println!` and `eprintln!`: `println(text)` is `println!("{}", text)`, and
  `println(f"...")` is `println!(f"...")` or `println!("...")`. The old calls are an error whose help
  shows the macro ([ADR-0116](docs/adr/0116-printing-macros.md)).
- **Breaking:** `[library]` in `Nova.toml` is now `[lib]`, as Cargo's
  ([ADR-0115](docs/adr/0115-libraries-and-binaries.md)).
- **Breaking:** modules are declared as in Rust ([ADR-0111](docs/adr/0111-modules-as-rust.md)).
  A file is part of the program only if a `mod name;` declares it, in the file of its parent
  module; to migrate, add `pub mod name;` for each module a path reached. `mod` is a keyword.
  A module may be `name.sag` next to `name/` or `name/mod.sag` (both is `E0209`, neither
  `E0210`); `mod name { ... }` declares an inline module. Visibility gains `pub(pkg)` and
  `pub(super)`, also on `mod` and `use`; `pub use` re-exports (`E0211`), and `use path::*;`
  imports every visible name (`E0212` where two globs disagree). The language server analyzes
  only the tree of `main.sag`, `lib.sag` or `build.sag`, hints at files no `mod` reaches,
  completes the files of the directory after `mod ` and goes from `mod name;` to its file; the
  VS Code extension knows `mod` and has the snippets `mod` and `modb`.

- The runtime's core starts moving to Sagitario, as `std::core`, which every program compiles and
  only `std` can name: hashing strings and the total order of floats are Sagitario code
  ([ADR-0110](docs/adr/0110-the-core-in-sagitario.md)), and so are panics, which a static
  `Atomic` of `std` orders between threads
  ([ADR-0126](docs/adr/0126-atomic-statics-and-panics-in-the-core.md)), the debug form of values
  (`{:?}`) and printing, class instances (their creation, destruction, weak references and
  `reflect`), strings, their API and parsing, `StringBuilder`, `CString`, lists, slices, statics, threads,
  tasks (the executor and `spawn_blocking`), starting and ending the program (its leak check,
  `exit` and `abort`), formatting floats and `std::hint::black_box`
  ([ADR-0127](docs/adr/0127-the-order-of-the-core.md)). `runtime/sagitario_runtime.c` is gone: what
  stays C is the header the generated code includes
  ([ADR-0129](docs/adr/0129-the-core-complete.md)). Every program includes
  `<stdatomic.h>`; with `cl`, `sag` and the bootstrap pass `/experimental:c11atomics`.

### Removed

- gcc, MSVC `cl` and MinGW are no longer supported: clang is the one C compiler, and CI tests each
  platform once with it, as the backend moves to LLVM
  ([ADR-0130](docs/adr/0130-an-llvm-backend.md), Q902).

### Fixed

- The generated C passes the pointer itself where it took the address of what a pointer points
  to (`&*p`): MSVC's C11 atomics (`cl /experimental:c11atomics`) read `*p` of an `_Atomic` value
  as a value, so the atomic statics of `std::core` did not compile with `cl`.
- `sag fmt` and the language server format files with `\r\n` line endings (a Windows checkout)
  as those with `\n`, keeping their line endings; before, the `\r` broke comments and the order
  of imports. Diagnostics no longer underline the `\r` of a line.
- A thread started by C that calls Sagitario no longer leaks the runtime's stack of drops.
- CI updates LLVM on Windows, whose Visual Studio needs a newer clang for C++ sources.
- An error inside a type (`MutexGuard<{error}>`) or in an argument of a generic call no longer
  causes a second mismatch or "cannot infer" error.
- A pattern naming a variant that does not exist no longer makes the arms after it unreachable,
  nor its `match` non-exhaustive.
- The language server no longer reports `env!` of a variable that the editor's environment lacks,
  such as those a build or the test harness sets: it reads it as `""`, as rust-analyzer does, and
  goes on to report the program's other errors. `sag check` and `sag build` still report it.
- The language server shows the hover and the definition of what the arguments of `println!` and
  the other formatting macros call, and the outline of items written by `macro_rules!` no longer
  makes VS Code fail with "selectionRange must be contained in fullRange".
- The language server analyses packages as Nova builds them
  ([ADR-0112](docs/adr/0112-language-server-packages-and-inlay-hints.md)): `build.sag` sees
  `bindgen`, the dependencies of `Nova.toml` are loaded, and `env!("OUT_DIR")` is the directory of
  the package's build script, which the server runs when it never ran, so the C functions of the
  bindings it includes are found inside `unsafe`. Errors of macros no longer keep hover on the text
  the file had when it was opened, and hover shows `{unknown}` for a type that could not be
  inferred.

- The language server knows the type of any receiver before `.`: chains of builtin methods
  (`words.first().unwrap().`), calls of paths (`fs::read_to_string(path).`), C functions and
  generic methods (`holder.get().`, whose `T` is substituted), so `Option` and `Result` values
  offer `unwrap`, `expect` and the rest, with their signatures. It also answers while the document
  has a syntax error, from the text without what is being typed and from the last analysis that
  parsed. `into` and `try_into` come after a value's own methods.

- On macOS for Intel, `std::fs` and `std::sys` called the symbols of 32-bit inodes (`stat`,
  `readdir`...), which AddressSanitizer reads as the 64-bit ones: every program listing a directory
  aborted under `--sanitize`. They call the `$INODE64` symbols now, as C's headers do, and files
  have their time of birth there too; on Apple's systems `realpath` is the POSIX one,
  `realpath$DARWIN_EXTSN`. The release builds, tests and installs on macOS again
  ([ADR-0108](docs/adr/0108-link-names.md)).

### Changed

- The seed is one for each host, `bootstrap/seed/<host>/`, for Windows and Linux on x86-64, Linux
  on AArch64 and macOS on both: since the standard library reaches each system through `@cfg`,
  the C the compiler generates for itself is that system's, and the seed generated on Windows
  broke the bootstraps of the others. `--update-seed` writes all of them from one machine with
  `sag check --dump=c --seed-host <host>`, and CI checks that each host generates its own
  ([ADR-0107](docs/adr/0107-a-seed-per-host.md)).

- **Breaking:** `include_str("path")` is now the macro `include_str!("path")`, as in Rust, valid in
  any expression and not only in constants; the old form is an error that gives the new one
  ([ADR-0104](docs/adr/0104-include-str-as-a-macro.md)). The seed keeps the units of the FFI of
  its C apart, `sag_ffi.c` and `sag_std_ffi.c`, which `--update-seed` writes
  and the bootstrap compiles on their own: since the standard library exports functions to the
  runtime, one file of C no longer compiled.

- **Breaking:** `io::ErrorKind` gains Rust's `ConnectionRefused`, `ConnectionReset`,
  `ConnectionAborted`, `NotConnected`, `AddrInUse`, `AddrNotAvailable`, `BrokenPipe`,
  `WouldBlock`, `TimedOut` and `Interrupted`, in Rust's order; a `match` on it without `_` must
  add them. A write to a pipe whose other end closed is now `BrokenPipe` rather than `Other`
  ([ADR-0100](docs/adr/0100-networking.md), Q697).

- Every operation of an atomic takes its ordering, as Rust's: `load(Ordering::SeqCst)`,
  `fetch_add(1, Ordering::Relaxed)`, `compare_exchange(current, desired, success, failure)`, with
  `std::sync::Ordering`; add `Ordering::SeqCst` to keep what a program did
  ([ADR-0098](docs/adr/0098-locks-orderings-and-threads.md), increment 1).

### Added

- C's own types at the FFI boundary: the C the compiler writes for calls between the program and
  C names the types of `std::ffi` as C does (`char`, `long`) and each `@repr(C)` type by its name,
  and callbacks reach C through trampolines with those types. A callback a C library calls with
  `const char *`, `long` or a pointer to one of its structs, as SDL's do, is now compatible C, and
  `--sanitize` no longer reports it. `strerror`, `fwrite` and `fread` are declared with C's types
  in `std::sys` ([ADR-0105](docs/adr/0105-c-types-at-the-ffi-boundary.md)).
- The macros of C headers in `bindgen`: `#define`s whose bodies are constants become `pub const`s
  of integers, floats, strings and characters, computed from other macros, enumeration constants
  and casts. `nova bindgen <header>` writes the bindings of a header once, as `bindgen-cli`. With
  them S4 is done: the harness generates and uses the bindings of the system's C library
  ([ADR-0103](docs/adr/0103-build-scripts-and-binding-generation.md), increment 5).
- `bindgen`, as Rust's: build scripts generate Sagitario declarations from C headers with
  `new bindgen::Builder().header("lib.h").allow_prefix("LIB_").generate()`, which preprocesses
  them with clang or gcc and writes `extern "C"` blocks with variadic functions and C globals,
  `@repr(C)` structs and unions, opaque types, enumerations as constants and nullable function
  pointers, leaving out with a comment what it cannot translate. A C function the program
  declares that no library defines is now an error of the program when linking, with how to link
  its library, and no longer an internal compiler error. The editor gains the snippet `bindgen`
  ([ADR-0103](docs/adr/0103-build-scripts-and-binding-generation.md), increment 4).
- Build scripts, as Cargo's `build.rs`: a package's `build.sag`, which Nova compiles and runs
  before the package with `OUT_DIR`, `TARGET`, `HOST`, `PROFILE` and the package's name, version
  and directory in its environment. Its output's `nova::link-lib`, `nova::link-search` and
  `nova::link-source` add to `[link]`, `nova::rerun-if-changed` and `nova::rerun-if-env-changed`
  say when it runs again, and `nova::warning` shows a warning. Each package's
  `env!("OUT_DIR")` is its own script's directory, through the new options `--env` and
  `--dependency-env` that Nova passes to `sag`. The editor gains the snippet `buildscript`
  ([ADR-0103](docs/adr/0103-build-scripts-and-binding-generation.md), increment 3).
- Rust's built-in macros: `include!("file.sag");` puts the items of a file in the module, as
  `include!(concat!(env!("OUT_DIR"), "/bindings.sag"))` will for build scripts;
  `include_str!` and `include_bytes!` give the text and the bytes of a file; `concat!` joins
  literals, and `env!` reads a variable of the compiler's environment. They are expanded when the
  file is parsed. Programs cannot define macros. The editor colors and completes them, and the
  language server gives them as `macro` semantic tokens, as rust-analyzer does
  ([ADR-0103](docs/adr/0103-build-scripts-and-binding-generation.md), increment 2).
- Calls of variadic C functions, as Rust's: `fn printf(format: *const c_char, ...) -> c_int;` in
  an `extern "C"` block, whose extra arguments keep their types; those C promotes (`u8`, `bool`,
  `f32`...) are errors that give the cast. Opaque C types, as bindgen writes them: a `@repr(C)`
  struct whose only field is `prv _unused: [u8; 0]`, used only behind pointers. `std::sys` calls
  `fcntl` itself, so the runtime loses its two C helpers for sockets, and the sockets of macOS and
  iOS are now closed in the programs a program starts. The editor colors `...` and gains the
  snippets `externvariadic` and `opaque`
  ([ADR-0103](docs/adr/0103-build-scripts-and-binding-generation.md), increment 1).
- Widths and precisions read from bindings in format strings, `{x:>width$}`, `{pi:.digits$}`, as
  Rust's inline arguments, and the debug form of an interface value, which is that of the value
  it holds instead of `dyn Name`; the grammar colors the bindings. With them every row of the
  audit of S2 is closed, and S2 is done ([ADR-0101](docs/adr/0101-the-rest-of-s2.md), increment 5).
- The prelude's `BitAnd`, `BitOr`, `BitXor`, `Not`, `Shl` and `Shr`: `&`, `|`, `^`, `!`, `<<`, `>>`
  and their `op=` on structs, enums, classes and type parameters implementing them, as Rust's;
  integers and `bool` implement them, so generic code bounded by them takes numbers too
  ([ADR-0101](docs/adr/0101-the-rest-of-s2.md), increment 4).
- `std::hash` with `Hasher` and `DefaultHasher`, Rust's SipHash-1-3, whose hashes are Rust's for
  the same bytes; and `Error::source`, the error that caused one, `None` by default
  ([ADR-0101](docs/adr/0101-the-rest-of-s2.md), increment 3).
- `contains` and `is_empty` of a range written directly (`(1..=9).contains(x)`); `std::ptr` with
  `null`, `null_mut`, `read`, `write`, `copy`, `copy_nonoverlapping` and `write_bytes`; and
  `path::components`, `has_root`, `is_absolute`, `is_relative`, `with_extension`,
  `with_file_name`, `strip_prefix`, `starts_with` and `ends_with`, with `path::Component`
  ([ADR-0101](docs/adr/0101-the-rest-of-s2.md), increment 2).
- `to_le_bytes`, `to_be_bytes` and `to_ne_bytes` of every integer type, and `from_le_bytes`,
  `from_be_bytes`, `from_ne_bytes` and `from_str_radix`; the operators `+`, `-`, `*` and `/` of
  `Duration`, and its `checked_` and `saturating_` arithmetic, `mul_f64`, `div_f64`,
  `from_secs_f64` and the `f32` ones, as Rust's
  ([ADR-0101](docs/adr/0101-the-rest-of-s2.md), increment 1).
- `sag lsp` completes `net` after `std::`.
- The options of the sockets of `std::net`, as Rust's: read and write time outs,
  `set_nonblocking`, `set_ttl`, `take_error` and `try_clone`; `TcpStream::connect_timeout`,
  `set_nodelay` and `peek`; and `UdpSocket::set_broadcast`, `peek` and `peek_from`
  ([ADR-0100](docs/adr/0100-networking.md), increment 4).
- `std::net::UdpSocket` with `bind`, `send_to`, `recv_from`, `connect`, `send`, `recv`,
  `peer_addr` and `local_addr`, `Send` and closed by `Drop`
  ([ADR-0100](docs/adr/0100-networking.md), increment 3).
- `std::net::TcpListener` and `TcpStream`, blocking sockets on `Read` and `Write` that are `Send`
  and close by `Drop`, `Shutdown`, and `ToSocketAddrs`, which the compiler implements for `String`
  (`"localhost:8080"`, looked up with the system's resolver) and the pairs of a name or an IP
  address and a `u16` port. A program using them links Winsock on Windows
  ([ADR-0100](docs/adr/0100-networking.md), increment 2).
- `std::net` with `Ipv4Addr`, `Ipv6Addr`, `IpAddr`, `SocketAddrV4`, `SocketAddrV6`,
  `SocketAddr` and `AddrParseError`: Rust's texts (IPv6 as RFC 5952 writes it), parsing with
  `try_from`, order, hashing and constants such as `Ipv4Addr::LOCALHOST`
  ([ADR-0100](docs/adr/0100-networking.md), increment 1).
- Constants of structs, enums and classes, `pub const NAME: Type = value;`, named `Type::NAME`
  and `Self::NAME`, as Rust's associated constants; `sag lsp` completes them after `Type::` and
  `Self::`, lists them in the outline and colors them in paths, and the snippet `typeconst`
  declares one ([ADR-0099](docs/adr/0099-associated-and-composite-constants.md), increment 2).
- Constants that are structs, enums, `Option`, `Result`, arrays and tuples of constants, written
  as literals, and the parts of a constant (`ORIGIN.x`, `PAIR.0`, `PRIMES[3]`) in other
  constants ([ADR-0099](docs/adr/0099-associated-and-composite-constants.md), increment 1).
- `std::thread::Builder` with `name` and `stack_size`, whose `spawn` returns an `io::Error` when
  the system cannot start the thread and is checked as `thread::spawn`; `thread::current`,
  `Thread` with `id`, `name` and `unpark`, `ThreadId`, `JoinHandle::thread`, `park`,
  `park_timeout` and `yield_now`. The system gets the name of each thread
  ([ADR-0098](docs/adr/0098-locks-orderings-and-threads.md), increment 4).
- `Channel::bounded(capacity)`, whose `send` waits for room, or with 0 for a receiver, as Rust's
  `sync_channel`; and `Channel::try_send`, `try_receive` and `receive_timeout`, with
  `TrySendError`, `TryReceiveError` and `ReceiveTimeoutError`
  ([ADR-0098](docs/adr/0098-locks-orderings-and-threads.md), increment 3).
- `Mutex::lock` and `try_lock`, with a `MutexGuard` that releases the lock when it goes, as
  Rust's; `std::sync::Condvar`, `RwLock` with its read and write guards, and `Barrier`; and
  `TryLockError`, `WaitTimeoutResult` and `BarrierWaitResult`
  ([ADR-0098](docs/adr/0098-locks-orderings-and-threads.md), increment 2).
- `std::sync::Ordering` and `fence`; `AtomicI8`, `AtomicU8`, `AtomicI16`, `AtomicU16`,
  `AtomicIsize` and `AtomicPtr<T>`; `fetch_and`, `fetch_or`, `fetch_xor`, `fetch_nand`,
  `fetch_max`, `fetch_min`, `fetch_update` and `compare_exchange_weak` on the atomics, and
  `fetch_not` on `AtomicBool`. A mismatch between two types of the same name notes that they
  differ ([ADR-0098](docs/adr/0098-locks-orderings-and-threads.md), increment 1).

- `std::process::abort` and `id`; `std::env::vars`, `set_var` and `remove_var` (`unsafe`, as in
  Rust 2024), `set_current_dir`, `current_exe`, `temp_dir` and `home_dir`, and the constants
  `env::OS`, `ARCH` and `FAMILY`; `sag lsp` completes `exit` and `abort` after `std::process::`
  ([ADR-0097](docs/adr/0097-processes-and-environment.md), increment 3).
- `std::process::Stdio` (`inherit`, `piped`, `null`, and `from` a `File`) and `Command::stdin`,
  `stdout` and `stderr`; `Command::spawn` and `Child`, with its pipes as the fields `stdin`,
  `stdout` and `stderr` (`ChildStdin` is a `Write`, the others `Read`), `id`, `wait`, `try_wait`,
  `kill` and `wait_with_output`; and `File::try_clone` and `as_raw_handle`
  ([ADR-0097](docs/adr/0097-processes-and-environment.md), increment 2).
- `take` and `replace` of an `Option` place, as Rust's: `child.stdin.take()` takes the value out of
  a `var` field and leaves `None` ([ADR-0097](docs/adr/0097-processes-and-environment.md),
  increment 1).
- `fs::metadata`, `symlink_metadata` and `File::metadata`, with the size, kind, read-only flag and
  times of a file as `SystemTime`s; `fs::remove_dir_all` and `fs::canonicalize`; `time::UNIX_EPOCH`
  and `SystemTime + Duration`; and `io::ErrorKind::Unsupported`
  ([ADR-0096](docs/adr/0096-streams-files-and-drop.md), increment 4).
- `std::io::BufRead`, `BufReader` and `BufWriter`, which flushes on its `drop`, and `io::stdin()`,
  `stdout()` and `stderr()` as readers and writers of bytes, with `Stdout::lock`
  ([ADR-0096](docs/adr/0096-streams-files-and-drop.md), increment 3).
- `std::io::Read` and `Write`, as Rust's, on slices, with `read_to_end`, `read_to_string`,
  `read_exact`, `write_all` and `write_str`; `std::fs::File`, which closes by `Drop` or `close`,
  with `seek`, `set_len` and `sync_all`; `OpenOptions` and `SeekFrom`
  ([ADR-0096](docs/adr/0096-streams-files-and-drop.md), increment 2).
- `Drop`, for classes: `drop` runs when the last strong reference to an instance goes, before its
  fields are released, and keeping `self` alive there panics; instances whose last references go
  together are now freed in the order those references went, so a list's elements go first to
  last ([ADR-0096](docs/adr/0096-streams-files-and-drop.md), increment 1).
- `std::collections::BinaryHeap`, as Rust's: a priority queue, the largest first, with
  `with_compare` for any other order, `into_sorted_list` and the debug form of its heap
  ([ADR-0095](docs/adr/0095-collections.md), increment 5).
- `std::collections::BTreeMap` and `BTreeSet`, as Rust's: B-trees ordered by their keys, with the
  methods of `Map` and `HashSet` in order, `first_key_value`, `pop_first`, `pop_last`, `range`,
  `range_from` and `range_to`, `for (key, value) in map`, comparison, order and hash by their
  entries, and the debug forms `{"a": 1}` and `{1, 2}`
  ([ADR-0095](docs/adr/0095-collections.md), increment 4).
- `std::collections::VecDeque`, as Rust's: a ring buffer with both ends, `deque[i]`, an iterator
  of two ends, comparison, order and hash by its elements, and the debug form `[1, 2]`; the
  method of an interface a type implements may return a subclass of the class declared
  ([ADR-0095](docs/adr/0095-collections.md), increment 3).
- `HashSet` in the prelude, as Rust's, keeping insertion order, with `==` by value, the operations
  between sets and the debug form `{1, 2}`; and `Map::get_key_value` and `Map::remove_entry`
  ([ADR-0095](docs/adr/0095-collections.md), increment 2).
- `Iterable` and `FromIterator`, as Rust's `IntoIterator` and `FromIterator`: `for` iterates over
  any type implementing `Iterable`, `collect()` makes any type implementing `FromIterator`, and
  lists, arrays, iterators, strings, maps and results implement them for bounds; and the module
  `std::collections` ([ADR-0095](docs/adr/0095-collections.md), increment 1).
- `Index` and `IndexMut`, as Rust's: `value[i]` calls `index`, and `value[i] = v`,
  `value[i] += v` or `value[i].field = v` read the element, change it and write it back with
  `index_set`; a type may be indexed by several types, and `map[key]` gives the value of a key
  or panics ([ADR-0094](docs/adr/0094-conversions-and-defaults.md), increment 5).
- The prelude functions `min` and `max` of any `Ord` type, `clamp` on every `Ord` type, and
  Rust's methods of `Ordering`: `reverse`, `then`, `then_with`, `is_eq`, `is_lt`...
  ([ADR-0094](docs/adr/0094-conversions-and-defaults.md), increment 4).
- `Default`, as Rust's: implemented by hand or with the attribute `@default` before a struct (the
  default of each field) or an enum (the variant marked `@default`), and by numbers, `bool`,
  `char`, strings, lists, maps, `Option`, tuples and arrays; `Type::default()` and
  `T::default()`, `unwrap_or_default` on `Option` and `Result`, `mem::take`, `mem::replace` and
  `mem::swap`, and struct update, `Config { verbose: true, ..Config::default() }`
  ([ADR-0094](docs/adr/0094-conversions-and-defaults.md), increment 3).
- `From`, `Into`, `TryFrom` and `TryInto`, as Rust's: `Type::from(x)` chooses the implementation
  by the type of `x`, every type is `From` itself, `x.into()` converts into the type expected or
  that of a bound `T: Into<U>`, and the prelude has Rust's conversions between numbers
  (`i64::from(5i32)`, `u8::try_from(300i32)`), characters, strings, lists and maps; `?` converts
  an error through `From` ([ADR-0094](docs/adr/0094-conversions-and-defaults.md), increment 2).
- Static functions in interfaces, such as `fn zero() -> Self;`, with or without a default,
  implemented by a type's body or an `impl ... for` block and called as `Type::zero()`,
  `Self::zero()` or `T::zero()` for a type parameter bounded by the interface
  ([ADR-0094](docs/adr/0094-conversions-and-defaults.md), increment 1).
- Rust's adapters and consumers of iterators (`enumerate`, `zip`, `chain`, `flat_map`, `flatten`,
  `take_while`, `sum`, `min`, `max`, `position`, `partition`, `unzip`...), `peek` on every
  iterator, `DoubleEndedIter<T>` with `rev` and `next_back` for those of lists, slices, ranges
  and strings, and `collect` into a `Map`, a `String` or a `Result` when the context expects one
  ([ADR-0093](docs/adr/0093-everyday-methods.md), increment 5).
- `Map::update`, `upsert` and `get_or_insert`, which do what Rust's `entry` is used for, with
  `retain`, `extend`, `iter` (pairs) and `Map::from` a list of pairs
  ([ADR-0093](docs/adr/0093-everyday-methods.md), increment 4).
- Rust's methods of lists (`extend`, `append`, `retain`, `dedup`, `drain`, `split_off`,
  `binary_search`, `sort_by_key`, `windows`, `chunks`, `min`, `max`, `List::with_capacity`...), and
  those of slices, which arrays and lists have too (`contains`, `sort`, `reverse`, `fill`, `swap`,
  `copy_from_slice`...); lists and arrays are compared, ordered and hashed by their elements, and
  maps compared by their entries ([ADR-0093](docs/adr/0093-everyday-methods.md), increment 3).
- Rust's methods of `String` (`rfind`, `split_once`, `strip_prefix`, `split_whitespace`,
  `char_indices`, `to_uppercase` with Unicode's full mappings...), `String::from_utf8` and
  `from_utf16`, the Unicode properties of `char` (`is_alphabetic`, `is_numeric`, `is_uppercase`...)
  and `char::from_digit`, and `StringBuilder::insert`, `truncate` and `pop`
  ([ADR-0093](docs/adr/0093-everyday-methods.md), increment 2).
- `assert`, `assert_eq`, `assert_ne`, `unreachable` and `todo`, which panic at the line of their
  call, and Rust's other methods of `Option` and `Result` (`ok_or`, `or`, `and`, `xor`, `map_or`,
  `zip`, `flatten`, `ok`, `err`, `expect_err`...); `Option` and `Result` are compared, ordered and
  hashed when the values they hold are ([ADR-0093](docs/adr/0093-everyday-methods.md), increment 1).
- Tuples: `(i32, String)` types, `(a, b)` values and `t.0` reads, compared, ordered and hashed
  when their elements are, so they sort and key maps, with a debug form `(1, "a")`
  ([ADR-0092](docs/adr/0092-tuples.md), increment 1), and tuple patterns, `(a, b)` and
  `(first, .., last)`, in `match`, `if let`, `while let`, `const`, `var` and `for`
  (`for (index, value) in pairs`), with matches on tuples checked for every case (increment 2).
- Global state: `static` and `static var`, one `Send` value for the program computed on its first
  use ([ADR-0083](docs/adr/0083-global-state.md)), and `@thread_local static var`, one value per
  thread.
- Conditional compilation with `@cfg(...)` on items, `use` and the functions and statics of
  `extern` blocks: `windows`, `unix`, `target_os`, `target_arch`, `target_pointer_width`, `all`,
  `any` and `not` ([ADR-0085](docs/adr/0085-conditional-compilation-and-std-time.md)).
- C's global variables in `extern "C"` blocks, `static NAME: T;` and `static var NAME: T;`, used
  inside `unsafe` ([ADR-0086](docs/adr/0086-c-globals-and-std-io.md)).
- Bitwise operators and shifts, as Rust's: `&`, `|`, `^`, `!` on integers, `<<` and `>>`, with
  `&=`, `|=`, `^=`, `<<=` and `>>=` and Rust's precedence; a shift by the width or more panics in
  debug builds ([ADR-0088](docs/adr/0088-bitwise-operators-and-integer-methods.md)).
- The integer methods spec 2 promised: `wrapping_*`, `checked_*` (giving `Option`) and
  `saturating_*`, with `count_ones`, `leading_zeros`, `trailing_zeros`, `rotate_left`,
  `rotate_right`, `swap_bytes` and `is_power_of_two`; and `i32::MIN`, `i32::MAX` and those of
  every integer type.
- `Display`, a prelude interface with `to_string()`: format strings interpolate the structs,
  enums and classes implementing it, and numbers, `bool`, `char` and `String` have
  `to_string()` ([ADR-0089](docs/adr/0089-display-debug-and-format-specifiers.md)).
- Format specifiers, Rust's mini-language after a `:` in the braces of a format string:
  width, fill and alignment, `+`, zero padding, precision, and `x`, `X`, `o`, `b`, `e`, `E`
  (`f"{price:>8.2}"`, `f"{mask:#06x}"`).
- The debug form of any value, `{x:?}` and the multi-line `{x:#?}`, which the compiler gives every
  type: `Point { x: 1, y: 2 }`, `Some(1)`, `[1, 2]`, `{"a": 1}`, strings with Rust's escapes, and
  cycles of classes cut as `Name { .. }`.
- `std::hint::black_box`, and a suite of nine benchmarks against Rust, C, C#, JavaScript and
  Python, run with `sag run tools/bench.sag` ([ADR-0090](docs/adr/0090-benchmarks.md)); with
  `--race`, the results as a race of the languages, an HTML page, and with `--video` an MP4 when
  `ffmpeg` is installed. The runner records the peak memory of each program, and
  [`docs/benchmarks.md`](docs/benchmarks.md) the first results and the work they point at.
- An audit of the standard library against Rust's ([`docs/std-audit.md`](docs/std-audit.md)), the
  plan of S2, with a suite of benchmarks against Rust, C, C#, JavaScript and Python.
- The language server completes `@cfg` conditions, attributes and their representations, and
  shows the types of constants; the VS Code extension gains snippets for `@thread_local`, `@cfg`
  and C globals.
- `tools/vscode.sag` packages the VS Code extension and installs it in the local VS Code.

### Changed

- `io::ErrorKind` has a variant more, `Unsupported`, so a `match` over it that names every kind
  needs its arm ([ADR-0096](docs/adr/0096-streams-files-and-drop.md), increment 4).
- `rev()` works on any iterator with two ends, and is an error on the others, as in Rust;
  `list.iter()` and the other iterators with two ends have the type `DoubleEndedIter<T>`, which
  is an `Iter<T>` ([ADR-0093](docs/adr/0093-everyday-methods.md), Q627).
- The standard library is written in Sagitario on the C API of each system, gathered in the
  private module `std::sys`, instead of C in the runtime (S1 of the
  [roadmap](docs/roadmap-v2.md)): `std::time`, `std::env`, `std::path`, `std::io`, `std::fs`,
  `std::process::Command`, the dynamic libraries of `std::ffi::Library`, `std::sync` and
  `std::thread`. About 2,000 lines of C leave the runtime. On Windows, `Command` reads the pipes
  of the child with overlapped I/O instead of threads. The atomics of `std::sync` are `_Atomic`
  fields of an intrinsic type of the standard library, `std::sys::Atomic`, instead of runtime
  objects ([ADR-0087](docs/adr/0087-atomic-storage-and-std-sync.md)).
- Generated programs count references through inline functions, reach list elements with the
  size of their type as a constant, push inline while a list has room, and compare primitives in
  generic code with C's own operators.
- A pass over SIR removes the retain and the release of a temporary moved into a binding, a
  field or an element, and pairs of counts with nothing between them
  ([ADR-0091](docs/adr/0091-fewer-reference-counts.md)).
- `List::sort` and `sort_by` are a merge sort through one buffer with runs sorted by insertion,
  about 5 times faster; `Map` compares keys only when their hashes match, and a `Channel` wakes
  its receivers only when one waits.
- The standard library's C declarations go into a C file of their own (`sag_std_ffi.c`), so they
  never clash with a program's, and it declares only the C functions the program uses.
- The roadmap is replanned as a complete language with a standard library like Rust's; the game
  engine moves to a project of its own ([ADR-0084](docs/adr/0084-a-complete-language-and-the-engine-apart.md)).

### Fixed

- An interface that cannot be a type (one that mentions `Self`, has methods with type parameters
  or, now, static functions) written as a type inside a function body is an error (`E0329`), as
  it already was in declarations; it was accepted there.
- On Windows, `Command` runs a program given by a relative path written with `/`
  (`build/tool.exe`), which `CreateProcessW` did not find.
- A statement starting with a block-like expression (`if`, `match`, `unsafe { }`, a block) ends at
  its `}`: `unsafe { f() } * p` no longer parses as a multiplication. Another operator there is
  an error (`E0100`) that asks for parentheses.

### Fixed

- A `for` over an iterator that is a part of another value, such as `option.unwrap()`, was an
  internal compiler error.

## [0.20.0] - 2026-11-10

### Added

- A complete FFI: C layouts with `@repr(C)` structs, unions and enums, C function pointers,
  `&raw const` and `&raw mut`, buffers in lists, `std::mem` and dynamic libraries with
  `std::ffi::Library` ([ADR-0078](docs/adr/0078-ffi-without-c-shims.md)).
- References in parameters (`&T`, `&mut T`) with a borrow checker, slices and borrowed lists
  ([ADR-0079](docs/adr/0079-references-and-borrowing.md)); `fs::write_bytes` for slices of bytes.
- Operator overloading through interfaces: `impl ... for` blocks, several implementations of an
  interface, arithmetic through `Add`, `Sub`, `Mul`, `Div`, `Rem` and `Neg`, and comparison of
  structs, enums and type parameters through `Eq` and `Ord`
  ([ADR-0081](docs/adr/0081-operator-overloading.md)).
- Format strings `f"..."` with `{expr}` interpolation
  ([ADR-0082](docs/adr/0082-format-strings.md)).
- `std::math`: constants, methods of numbers, non-finite float constants, powers, roots,
  logarithms and trigonometry ([ADR-0080](docs/adr/0080-std-math-trigonometry.md)).
- `tools/version.sag` changes the version in every file that holds it.
- The language server completes the methods of numbers, slices, pointers and references, and the
  editor highlights the expressions inside format strings and templates.

### Fixed

- The threads of `spawn_blocking` jobs that end after their executor are detached.

## [0.10.0] - 2026-10-28

### Added

- `async fn`, `await` and tasks with `std::task` (F8), also as methods, generic functions and
  values; blocking work on threads with `task::spawn_blocking`
  ([ADR-0073](docs/adr/0073-spawn-blocking.md)).
- The F8 acceptance program, an asynchronous pipeline of files.

## [0.9.0] - 2026-10-28

### Added

- `nova update self` updates Sagitario to the latest release.
- The VS Code extension is published with the releases
  ([ADR-0071](docs/adr/0071-vscode-extension-with-the-releases.md)).
- One-command installers for each platform ([ADR-0069](docs/adr/0069-installers.md)).

### Fixed

- Nova hashes downloaded archives with .NET on Windows instead of `Get-FileHash`.
- `c_char` is `u8` when the compiler runs on Linux for ARM.

## [0.8.0] - 2026-10-27

The first release: the language through F6, with a compiler written in Sagitario.

### Added

- The core language (F1): variables, operators, control flow, ARC strings, structs, methods,
  fixed arrays, enums, `match`, `Option`, `Result` and `?`, the `String` API, `StringBuilder`,
  `panic`, modules with `use` and visibility, and an FFI with `extern "C"`, `unsafe`, raw
  pointers, `@export` and `@repr(C)`; diagnostics with codes, suggestions and colors.
- Classes (F2) with ARC, inheritance with `override`, `abstract` and dynamic dispatch, `weak`
  fields, interfaces with fields and default methods, monomorphized generics with bounds,
  closures and function values, and builds with sanitizers.
- The standard library (F3): `std::env`, `std::io`, `std::fs`, `std::path`, `std::time` and
  `std::process` with `Command`.
- Nova (F3), the package manager: `Nova.toml`, `new`, `init`, `build`, `run`, `check`, `clean`,
  dependencies by path, libraries (`.a`, `.so`, `.dylib`, `.dll`) with a C header, `[link]` for
  C libraries and sources, and cross-compilation to Android and iOS with `--target`.
- Concurrency (F4): `std::thread` with an inferred `Send`, `Mutex`, atomics and channels in
  `std::sync`.
- Module-level constants, `include_str`, `if let` and `while let` (F5).
- The compiler in Sagitario (F5, F6): lexer, parser, resolver, type checker, SIR and C code
  generation, with dumps of each pass, built from a seed of the C it generates for itself and
  checked to reach a fixed point.
- The language server `sag lsp` with semantic tokens, hover and definitions, and the VS Code
  extension with highlighting, snippets and a file icon (F6).
- Nova and the test harness written in Sagitario.
- Release archives built from the seed and published when a tag is pushed
  ([ADR-0068](docs/adr/0068-releases-and-distribution.md)).
- MSVC `cl` support.

### Removed

- The first compiler, written in Rust: Sagitario compiles itself. `sagc` is renamed `sag`, and the
  standard library moves to `compiler/std`.

[Unreleased]: https://github.com/Juanestban/sagitario/compare/v0.20.0...HEAD
[0.20.0]: https://github.com/Juanestban/sagitario/compare/v0.10.0...v0.20.0
[0.10.0]: https://github.com/Juanestban/sagitario/compare/v0.9.0...v0.10.0
[0.9.0]: https://github.com/Juanestban/sagitario/compare/v0.8.0...v0.9.0
[0.8.0]: https://github.com/Juanestban/sagitario/releases/tag/v0.8.0
