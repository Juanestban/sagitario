# Nova, the package manager

Rationale: [ADR-0040](adr/0040-nova-package-manager.md).

Nova creates, builds, runs and checks Sagitario packages. It compiles them with the same
compiler as `sag`, which stays the tool for single files.

```sh
nova new hello        # creates hello/ with Nova.toml and src/main.sag
cd hello
nova run              # Compiling hello v0.1.0 / Hello, world!
```

## A package

```
hello/
  Nova.toml           the manifest
  .gitignore          `/target`
  src/
    main.sag          the root module `pkg` of a program
    util/strings.sag  the module `pkg::util::strings`
  target/
    debug/hello       built by `nova build` (`hello.exe` on Windows)
    release/hello     built by `nova build --release`
```

A package has a **library**, `src/lib.sag`, and any number of **programs**, as a Cargo package
([ADR-0115](adr/0115-libraries-and-binaries.md)): `src/main.sag`, named as the package, each
`src/bin/<name>.sag` or `src/bin/<name>/main.sag`, named `<name>`, and those `[[bin]]` declares. It
needs a library or at least one program. Each root's other modules are the files it declares with
`mod`, as described in [modules](spec/09-modules.md).

```
geo/
  Nova.toml
  src/
    lib.sag           the library: `use geo::...` in the programs and in other packages
    main.sag          the program `geo`
    bin/cube.sag      the program `cube`
    bin/plot/main.sag the program `plot`, with its modules next to it
```

The programs of a package see its library as a dependency named as the package, `geo::square(2.0)`,
with the package's own dependencies: they use it as any other package would, through its public
items. Other packages depend on the library only.

Programs use libraries through [dependencies](#dependencies), and C uses them through the
[library outputs](#library-outputs) that `nova build` writes.

## Commands

| Command | Effect |
|---|---|
| `nova new <name>` | Creates the directory `<name>` with a new program (`--lib`: a library) |
| `nova init` | Creates a package in the current directory, named after it (`--name <name>` to choose; `--lib`). It never replaces a file: an existing `src/main.sag` or `src/lib.sag` decides the kind of package |
| `nova build` | Compiles each program of the package into `target/debug/<program>`, and the library's [outputs](#library-outputs) when the package has no programs or `[lib] outputs` asks for them |
| `nova run [-- args]` | Compiles and runs the program with `args`; Nova exits with the program's exit code. A package with several programs needs `--bin <name>` |
| `nova check` | Checks the library, then each program, without generating code |
| `nova package --target <target>` | Builds an app to install: a signed APK for Android, a signed `.app` for iOS ([apps](#apps)) |
| `nova clean` | Removes `target/`, the outputs of [build scripts](#build-scripts) with it |
| `nova fmt` | Formats the `.sag` files of the package as `sag fmt`, with its `sagitariofmt.toml` ([the formatter](fmt.md)); `--check` reports instead of writing |
| `nova update self` | Updates Sagitario (`sag` and `nova`) to the latest release ([updating](#updating)) |
| `nova bindgen <header>` | Writes the Sagitario declarations of a C header once, to standard output or `--output <file>` ([bindings](#bindings-from-c-headers)); it needs no package |
| `nova help`, `nova version` | Usage and version |

`build`, `run`, `check`, `clean` and `fmt` work in the package's directory or any directory below it:
Nova uses the nearest `Nova.toml` above.

| Option | Commands | Effect |
|---|---|---|
| `--bin <name>` | build, run, check | Only the program `name` of the package |
| `--release` | build, run | Optimizes, and integer overflow wraps; output in `target/release/` |
| `--sanitize` | build, run | AddressSanitizer and UndefinedBehaviorSanitizer, where the C compiler has them |
| `--sanitize=thread` | build, run | ThreadSanitizer instead, where the C compiler has it (Linux, macOS) |
| `--emit-c` | build, run | Also writes the generated C next to the executable or the library |
| `--cc <compiler>` | build, run | The C compiler; overrides `SAG_CC` |
| `--target <target>` | build, check, package | Compiles for another machine ([targets](#targets)) |
| `--sandbox` | build, run, check | Sandboxes the package and its dependencies ([sandboxed packages](#sandboxed-packages)) |
| `--trust <name>` | build, run, check | With a sandbox, leaves the dependency `name` unrestricted |
| `--sign <identity>`, `--profile <file>` | package | The identity and provisioning profile of a `.app` for iOS devices |
| `--diagnostic-format <fmt>` | build, run, check | `human` (default) or `short` |

Exit codes: 0 on success, 1 when the package has errors or a command fails, 2 for invalid
usage, and the program's own code for `nova run`.

## Updating

`nova update self` replaces `sag` and `nova` in the directory of the running Nova, such as
`~/.sagitario/bin`, with those of the latest release of Sagitario
([ADR-0070](adr/0070-nova-update-self.md)). It downloads the release with the `curl` of the system,
checks it against the `SHA256SUMS` of the release, and keeps the previous tools as `sag.old` and
`nova.old` until the next update. When the installed version is the latest, it says so.

| Option | Effect |
|---|---|
| `--check` | Only says whether there is a newer release |
| `--version <X.Y.Z>` | Installs that release instead, newer or not: `--version` with the previous version goes back to it |
| `--from <url>` | Downloads from a directory with the archives and `SHA256SUMS` instead of the GitHub Release |

## `Nova.toml`

```toml
[package]
name = "hello"
version = "0.1.0"
description = "Greets the world"   # optional
authors = ["Ada <ada@example.com>"] # optional
license = "MIT OR Apache-2.0"        # optional
```

| Key | Value |
|---|---|
| `name` | Required. Lowercase letters, digits, `_` and `-`, starting with a letter (`my-app`, `my_app`). Other packages import it with `_` for each `-` (`my_app`), which must be neither a keyword nor `pkg`, `self`, `super`, `std` or `prelude` ([ADR-0124](adr/0124-package-names-with-hyphens.md)) |
| `version` | Required. A [Semantic Versioning](https://semver.org) version: `MAJOR.MINOR.PATCH`, optionally followed by `-pre.release` and `+build` |
| `description`, `license` | Optional strings |
| `authors` | An optional array of strings |
| `sandbox` | An optional boolean: `true` sandboxes the package as `--sandbox` ([sandboxed packages](#sandboxed-packages)) |
| `plugin-host` | An optional boolean: `true` builds the programs of the package so that they load [plugins](spec/10-ffi.md#plugins) |

`[dependencies]` lists the package's [dependencies](#dependencies), `[lib]` and `[[bin]]` describe
its [library and programs](#lib-and-bin), and `[link]` adds [C libraries and sources](#linking-c).
Any other key or table is an error.

### `[lib]` and `[[bin]]`

```toml
[lib]
path = "src/geo.sag"          # the root of the library; `src/lib.sag` by default
outputs = ["static"]          # the C outputs of `nova build` (library outputs, below)

[[bin]]
name = "area"                 # the name of the program and of its executable
path = "tools/area.sag"       # its root; by default `src/bin/<name>.sag`, `src/bin/<name>/main.sag`,
                              # or `src/main.sag` for the package's name

[[bin]]
name = "plot"
```

| Table | Key | Value |
|---|---|---|
| `[lib]` | `path` | The root of the library, relative to `Nova.toml` |
| `[lib]` | `outputs` | `"static"`, `"dynamic"` or both: the [library outputs](#library-outputs). Without it, a package with programs builds none, and one without builds both |
| `[[bin]]` | `name` | Required: ASCII letters, digits, `_` and `-` |
| `[[bin]]` | `path` | The root of the program, relative to `Nova.toml` |

- A `[[bin]]` named as a program found in `src/` replaces its root with `path`; any other adds a
  program. Two `[[bin]]` with one name are an error.
- `[library]`, the name of `[lib]` in earlier versions, is an error that says so.

### Syntax

`Nova.toml` uses a subset of [TOML](https://toml.io): table headers (`[package]`), `key = value`
lines with bare keys, comments (`#`) and these values:

| Value | Example |
|---|---|
| Strings, with the escapes `\"` `\\` `\n` `\t` `\r` `\b` `\f` `\uXXXX` `\UXXXXXXXX` | `"hello"` |
| Literal strings, without escapes | `'C:\path'` |
| Decimal integers, with `_` between digits | `1_000`, `-5` |
| Booleans | `true`, `false` |
| Arrays, over several lines if needed, with an optional trailing comma | `["a", "b"]` |
| Inline tables, on one line and without a trailing comma | `{ path = "../util" }` |
| Arrays of tables, each element after its own header | `[[bin]]` |

Other TOML features (dotted and quoted keys, multi-line strings, floats and dates) are reported as
unsupported.

## Dependencies

Rationale: [ADR-0041](adr/0041-dependencies-by-path.md).

```toml
[dependencies]
geometry = { path = "../geometry" }
```

```sag
use geometry::shapes::Circle;

fn main() {
  println!(`${geometry::area(Circle { radius: 2.0 })}`);
}
```

- A dependency is a library package found by its `path`, relative to the directory of the
  `Nova.toml` that names it (or absolute). Its key must be the dependency's own `name`.
- Its name is a path root in the dependent package, like `std`: `use geometry::shapes::Circle;`
  or `geometry::area(c)`. A module-level item or import with the same name hides it.
- A name with `-` is written with `_` in code, as in Rust: the dependency `luna-engine` is
  `use luna_engine::Engine;`. Two dependencies that would be written the same (`my-lib` and
  `my_lib`) are an error (`N0002`). A library named with `-` builds files named with `_`
  (`libluna_engine.a`, `luna_engine.h`); a program keeps its name (`target/debug/my-game`).
- Only its `pub` items can be used, through the path of the module declaring them or of a
  `pub use` re-exporting them: `pub mod` and `pub` mark its API.
- Each package sees only its own dependencies by name. A package reached through several
  dependencies (the same directory) is compiled once.
- Packages cannot depend on each other in a cycle.
- The whole graph is compiled together into one program, so a generic function of a dependency
  is instantiated with the types its users pass.
- Errors in a dependency's code are reported with the paths of its files.
- Not yet: dependencies from git or a registry (and with them `Nova.lock`), renaming a
  dependency, development dependencies, features and optional dependencies.

## Library outputs

Rationale: [ADR-0042](adr/0042-library-outputs-and-linking-c.md).

`nova build` in a package with a library and no programs, or with `[lib] outputs`, builds files that C (or any language calling C) links against, with a
header declaring what they export:

| | Static library | Dynamic library |
|---|---|---|
| Linux | `libgeo.a` | `libgeo.so` |
| macOS | `libgeo.a` | `libgeo.dylib` |
| Windows (MSVC) | `geo.lib` | `geo.dll`, with the import library `geo.dll.lib` |
| Windows (MinGW) | `libgeo.a` | `geo.dll`, with the import library `libgeo.dll.a` |

All of them, and the header `geo.h`, go to `target/debug/` (or `target/release/`).
`[lib] outputs = ["static"]` (or `["dynamic"]`) builds only one kind. `outputs = ["plugin"]`, alone,
builds the library as a [plugin](spec/10-ffi.md#plugins) (`libgame.so`, `libgame.dylib`) for a
program of a package with `plugin-host = true`.

```sag
/// The squared distance between two points.
@export("geo_distance2")
pub extern "C" fn distance2(a: Point, b: Point) -> f64 { ... }
```

```c
#include "geo.h"
double d = geo_distance2(a, b);   /* cc main.c libgeo.a -lm */
```

- A library exports the `extern "C" fn` functions of its package and of its dependencies
  ([FFI](spec/10-ffi.md#exporting-functions)); a dynamic library exports nothing else, not even
  the runtime's functions. A library without exported functions builds with a warning.
- The header declares the exported functions with fixed-width C types (`int32_t` for `i32` and
  `c_int`, `double` for `f64`; `c_char` is `char`), defines the `@repr(C)` structs they use, and copies the `///`
  comments. It works from C and C++.
- The library contains the runtime. Programs linking the static library on Linux also need
  `-lm`.
- A panic in an exported function prints its message and ends the whole process with exit code
  101: it never unwinds into C.
- Two static libraries built by Sagitario cannot be linked into one program, since both contain
  the runtime; dynamic libraries can.
- Building a static library needs an archiver: `SAG_AR`, else `llvm-ar` next to the C
  compiler, else `llvm-ar` or `ar` on `PATH`.
- Libraries are never built with `--sanitize`, since the programs using them would need the
  sanitizer runtime.

## Linking C

```toml
[link]
libraries = ["sqlite3"]          # -lsqlite3
search_paths = ["vendor/lib"]     # -Lvendor/lib
sources = ["c/helpers.c"]         # compiled as C11 (C++20 for .cpp) and linked
frameworks = ["Cocoa"]            # -framework Cocoa, on macOS and iOS
```

- `[link]` applies to programs and libraries, and the `[link]` of every dependency applies to
  the program using it. Paths are relative to the directory of the `Nova.toml` naming them.
- The C functions are then declared in `extern "C"` blocks ([FFI](spec/10-ffi.md)).
- `sources` may be C++ files ending in `.cpp`, `.cc` or `.cxx`, compiled as C++20 with
  exceptions, and the program then links the standard library of C++: libc++ on Apple's systems
  and Android, libstdc++ on Linux and with MinGW, MSVC's with `cl` and clang for MSVC
  ([ADR-0121](adr/0121-decorators-and-cpp-sources.md), Q851).
- On macOS and iOS, `sources` may also be Objective-C files ending in `.m`, compiled with
  `-x objective-c -fobjc-arc`, and `frameworks` links Apple frameworks
  ([ADR-0119](adr/0119-linking-for-apple-and-raw-arguments.md)). For other targets both are
  errors: a package for several systems adds them from its build script when `TARGET` is a
  target of Apple.
- A source that does not compile, or a library the linker cannot find, is an error of the
  package, shown with the C compiler's or the linker's message.

## Build scripts

Rationale: [ADR-0103](adr/0103-build-scripts-and-binding-generation.md) (Q727-Q730), as Cargo's
`build.rs`.

```sag
// build.sag, next to Nova.toml
use std::env;
use std::fs;

fn main() {
  const out = env::variable("OUT_DIR").unwrap();

  fs::write(out + "/version.sag", "pub const BUILT_FOR: String = \"" + env::variable("TARGET").unwrap() + "\";\n").unwrap();
  println!("nova::link-lib=SDL3");
  println!("nova::rerun-if-changed=build.sag");
}
```

```sag
// src/main.sag
include!(concat!(env!("OUT_DIR"), "/version.sag"));
```

- A package with `build.sag` next to its `Nova.toml` has a build script: a program Nova compiles
  for this machine, with the build's `--release` and `--cc`, and runs in the package's directory
  before compiling the package, also for `nova check`. It sees the standard library, not the
  package's dependencies. The scripts of the dependencies run first.
- Its environment has `OUT_DIR` (`target/<profile>/build/<package>/out`, kept between runs),
  `TARGET` (the `--target` of the build, or this machine's), `HOST` (this machine's triple, as
  `x86_64-pc-windows-msvc`, `aarch64-apple-darwin` or `x86_64-unknown-linux-gnu`), `PROFILE`
  (`debug` or `release`), `NOVA_MANIFEST_DIR` (the package's directory, absolute),
  `NOVA_PKG_NAME`, `NOVA_PKG_VERSION`, and `SAG_CC` (the C compiler of the build). Paths are
  absolute. In the package, `env!("OUT_DIR")` is the directory of its own script.
- Lines of its output starting with `nova::` are directives; the rest is only kept in
  `target/<profile>/build/<package>/output`:

  | Directive | Effect |
  |---|---|
  | `nova::link-lib=NAME` | Links the library, as `libraries` of `[link]` |
  | `nova::link-search=PATH` | A directory for libraries, as `search_paths` |
  | `nova::link-source=PATH` | Compiles and links a C, C++ or Objective-C source, as `sources` |
  | `nova::link-framework=NAME` | Links an Apple framework, as `frameworks` |
  | `nova::link-arg=ARG` | Passes `ARG` to the linker as written, after the other arguments |
  | `nova::rerun-if-changed=PATH` | Runs it again when the file, or a file below the directory, changes |
  | `nova::rerun-if-env-changed=NAME` | Runs it again when the variable changes |
  | `nova::warning=MESSAGE` | Shows `warning: package@version: MESSAGE` |

  Relative paths start from the package's directory. Any other `nova::` line is an error.
- It runs again when the script, the `Nova.toml` or the C compiler change, or with the paths and
  variables of its `rerun-if-*` directives; without them, when any file of the package outside
  `target/` changes. Otherwise Nova reuses what its last run asked for. `nova clean` removes its
  outputs.
- A script that does not compile, panics, exits with another code than 0 or prints an unknown
  directive fails the build, with what it printed. It runs with the user's permissions, as a
  package's code does.

## Bindings from C headers

Rationale: [ADR-0103](adr/0103-build-scripts-and-binding-generation.md) (Q731-Q737), as Rust's
`bindgen`.

```sag
// build.sag
use std::env;

fn main() {
  new bindgen::Builder()
    .header("vendor/include/SDL3/SDL.h")
    .include_path("vendor/include")
    .allow_prefix("SDL_")
    .generate()
    .expect("the bindings of SDL")
    .write_to_file(env::variable("OUT_DIR").unwrap() + "/sdl.sag")
    .unwrap();

  println!("nova::link-lib=SDL3");
}
```

```sag
// src/main.sag
include!(concat!(env!("OUT_DIR"), "/sdl.sag"));
```

A build script sees the library `bindgen` as a package of that name, which Nova writes to
`target/<profile>/build/.bindgen/`. It runs the C compiler of the build (`SAG_CC` when it is clang
or gcc, else `clang`) as `-E` on the headers, for the build's `TARGET` when it is not `HOST`, and
reads the declarations of the result.

| `bindgen::Builder` | |
|---|---|
| `new bindgen::Builder()` | No headers yet |
| `header(file)` | A header to translate; several may be given |
| `allow_prefix(prefix)`, `allow_file(file)` | Only the declarations whose names start with `prefix`, or of that header, and the types they use |
| `block(name)` | Leaves `name` out |
| `include_path(dir)`, `define(name, value)`, `clang_arg(arg)` | `-Idir`, `-Dname=value`, and any argument of the C compiler |
| `target(triple)` | The target the headers are read for |
| `wrap_static_fns(true)`, `wrap_static_fns_path(file)` | Declares the `static` and `static inline` functions the headers define, through C wrappers that `generate` writes to `file` (by default `bindgen_static_wrappers.c` in `OUT_DIR`), as Rust's bindgen ([ADR-0120](adr/0120-engine-language-features.md), Q843) |
| `generate() -> Result<Bindings, bindgen::Error>` | Preprocesses and translates |

`Bindings` has `write_to_file(file) -> Result<(), bindgen::Error>`, `to_string()` and
`static_wrappers`, the C file of `wrap_static_fns` to link with `nova::link-source=`;
`bindgen::Error` has `message()` and `to_string()`.

Without `allow_*`, the declarations of the headers' directories are written, not those of the
system's headers they include. What C declares becomes:

| C | Sagitario |
|---|---|
| `int f(const char *s, ...);` | `pub fn f(s: *const std::ffi::c_char, ...) -> std::ffi::c_int;` in an `extern "C"` block |
| `extern int counter;`, `extern const char *const name;` | `pub static var counter: std::ffi::c_int;`, `pub static name: *const std::ffi::c_char;` |
| `struct`, `union` | `@repr(C) pub struct` and `pub union` with `pub` fields, `@repr(C, packed)` under `#pragma pack(1)` or `__attribute__((packed))`, and `@repr(C, align(N))` with `__attribute__((aligned(N)))` or `__declspec(align(N))`, also when packed if packing changes nothing, as in the uniform blocks of `sokol-shdc`; an anonymous one inside is `Outer__bindgen_ty_1`, held by a field `__bindgen_anon_1` when it has no name |
| `typedef struct Window Window;` without a definition, or used only behind pointers and not allowed | an [opaque type](spec/10-ffi.md#opaque-types) |
| `enum`, also anonymous | integer constants of its type: `int`, else `unsigned int`, as clang gives it (`int` with MSVC), and that type where the enum is used |
| `void (*)(int)` | `Option<unsafe extern "C" fn(std::ffi::c_int)>` |
| `T name[N]` | `[T; N]`; a parameter, `*mut T` |
| `char`, `int`, `unsigned long`... | `std::ffi::c_char`, `c_int`, `c_ulong`...; `float` and `double` are `f32` and `f64`, `bool` is `bool` |
| `int32_t`, `uint8_t`..., `size_t`, `ptrdiff_t` | `i32`, `u8`..., `usize`, `isize` |
| a `typedef` | the type it names; a `typedef` of a struct names the struct |
| `#define MASK 0xFFu`, `#define NAME "text"`, `#define RATIO 2.5`, `#define LETTER 'x'` | `pub const MASK: u32 = 255;` (`u32` or `i32` when the value fits, else `u64` or `i64`), `pub const NAME: String = "text";`, `pub const RATIO: f64 = 2.5;`, `pub const LETTER: u8 = 120;` |

A macro's value may use other macros, enumeration constants, casts and C's operators; macros
with parameters, and those whose bodies are no constants, are left out, as bindgen does. A macro
is chosen as any declaration: by the header that defines it, or by its name with `allow_prefix`.
A name that is a keyword of Sagitario gets `_` (`type_`). The bindings are written with paths such
as `std::ffi::c_int`, so they import nothing. Left out, with a comment saying why: bitfields,
`#pragma pack(2)` to `pack(4)`, fields with an alignment of their own, and packed structs whose
alignment packing would change (the struct is opaque); `static inline` functions without
`wrap_static_fns`, and the other functions defined in the headers; `long double`, `_Complex` and `__int128`, flexible array members, and symbols Sagitario
reserves (`__name`, `_Name`, `name_t`).

`nova bindgen` does the same once, from the command line, as `bindgen-cli`:

```sh
nova bindgen include/SDL3/SDL.h --include-path include --allow-prefix SDL_ --output src/sdl.sag
```

Its options are `--output <file>` (standard output without it), `--allow-prefix <prefix>`,
`--allow-file <header>`, `--block <name>`, `--include-path <dir>`, `--define <name>=<value>` and
`--target <target>`, each as the method of the same name, and they may repeat.

## Targets

Rationale: [ADR-0043](adr/0043-cross-compilation.md).

`--target` compiles for another machine; `sag targets` lists the targets:

| Target | Machine | Builds |
|---|---|---|
| `aarch64-linux-android` | Android on 64-bit ARM | programs and libraries |
| `armv7-linux-androideabi` | Android on 32-bit ARM | programs and libraries |
| `x86_64-linux-android` | Android on x86-64 (the emulator) | programs and libraries |
| `aarch64-apple-ios` | iOS devices | libraries |
| `aarch64-apple-ios-sim` | the iOS simulator on Apple silicon | libraries |
| `x86_64-apple-ios` | the iOS simulator on Intel Macs | libraries |

```sh
nova build --target aarch64-linux-android   # target/aarch64-linux-android/debug/
nova check --target armv7-linux-androideabi
```

- Builds for a target go to `target/<target>/debug/` (or `release/`). `sag build --target`
  works too, and `nova check --target` checks the program as the target sees it.
- **Android** uses the NDK: `ANDROID_NDK_HOME`, else `ANDROID_NDK_ROOT`, else the newest NDK in
  the `ndk` directory of `ANDROID_HOME` or `ANDROID_SDK_ROOT`. The minimum API level is 24
  (Android 7.0). A library's `.so` is what an app loads with JNI; programs run with `adb shell`.
- **iOS** needs macOS with Xcode, found through `xcrun`; the minimum version is iOS 13.0. iOS runs
  no standalone programs, so only libraries build, and only the static one unless
  `[lib] outputs` asks for the dynamic one too; `nova package` puts the program in a
  [`.app`](#apps).
- The sizes of `isize`, `usize`, `c_long` and the sign of `c_char` follow the target
  ([FFI](spec/10-ffi.md#stdffi)): a literal that fits on one target may not fit on another.
- Programs built for a target cannot run on this machine (`nova run --target` is an error), and
  `--sanitize` only works for this machine. Running on a device or an emulator is not
  automated yet.
- Other targets, such as Linux from Windows, are not supported yet.

## Apps

Rationale: [ADR-0122](adr/0122-callbacks-protected-simd-and-packages.md), Q858. `nova package`
builds an app to install, as cargo-apk and cargo-mobile2 do for Rust:

```sh
nova package --target aarch64-linux-android   # target/aarch64-linux-android/debug/<name>.apk
nova package --target aarch64-apple-ios-sim   # target/aarch64-apple-ios-sim/debug/<name>.app
nova package --target aarch64-apple-ios --sign "Apple Development: ..." --profile game.mobileprovision
```

- **Android**: the package's library, built as `lib<name>.so`, in an APK whose `NativeActivity`
  loads it: the library exports `ANativeActivity_onCreate`, as `sokol_app.h` does. Nova needs the
  Android SDK (`ANDROID_HOME` or `ANDROID_SDK_ROOT`), and uses its newest build tools (aapt,
  zipalign, apksigner) and platform. It signs with Android Studio's debug key,
  `~/.android/debug.keystore`, which it creates with the JDK's `keytool` when missing.
- **iOS**: the package's program in `<name>.app`, with an `Info.plist` (iOS 13.0, iPhone and iPad).
  For the simulator it is signed ad hoc, and `xcrun simctl install` installs it. For devices,
  `--sign` names the identity (`security find-identity -v -p codesigning`) and `--profile` the
  provisioning profile, whose entitlements it is signed with.
- The identifier of the app is `org.sagitario.<name>`.

## Sandboxed packages

Rationale: [ADR-0122](adr/0122-callbacks-protected-simd-and-packages.md), Q857. Code downloaded
with a game, as s&box's, builds sandboxed: with `sandbox = true` in `[package]`, or `--sandbox`.
The engine that loads it is trusted with `--trust`:

```sh
nova build --sandbox --trust luna
```

The package and its other dependencies cannot use `unsafe` blocks, declare `unsafe` functions, C
functions, `extern "C" fn` or `@export`, import `std` itself, or name `std::env`, `std::ffi`,
`std::fs`, `std::net`, `std::process` and `std::thread`: each is an error `E0213` when compiling.
What the game needs from the machine, the engine gives it through safe functions.

## Errors

Errors in `Nova.toml` and in the package's layout have codes with the prefix `N`, and are shown
like the compiler's diagnostics, with their location:

```
error[N0006]: `Hello App` is not a valid package name: it must start with a lowercase letter and have only lowercase letters, digits, `_` and `-`
 --> Nova.toml:2:8
  |
2 | name = "Hello App"
  |        ^^^^^^^^^^^
  = note: the name of a package is the path root other packages import it with
  = help: use `hello_app`
```

| Code | Meaning |
|---|---|
| N0001 | Text that is not the TOML subset of `Nova.toml` |
| N0002 | A key or table defined twice |
| N0003 | A key or table that `Nova.toml` does not have |
| N0004 | A missing `[package]` table, `name` or `version` |
| N0005 | A value of the wrong type |
| N0006 | An invalid package name |
| N0007 | An invalid version |
| N0008 | A part of `Nova.toml` that is not available yet (dependencies by `version` or `git`) |
| N0009 | A package with neither a library nor a program |
| N0010 | A dependency whose `path` holds no package |
| N0011 | A dependency whose package has another name |
| N0012 | A dependency that is a program, not a library |
| N0013 | Packages that depend on each other in a cycle |
| N0014 | A value that the key does not accept (a library output, a library name, a source not ending in `.c`) |
| N0015 | A table that does not apply to this kind of package (`[lib]` without a library) |
| N0016 | A path in `[link]`, `[lib]` or `[[bin]]` that does not exist |
