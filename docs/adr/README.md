# Architecture Decision Records

Each ADR records **why** a decision was made and which alternatives were rejected. The rules
themselves live in the [specification](../spec/README.md) and in
[architecture.md](../architecture.md).

ADRs are immutable once accepted. To change a decision, write a new ADR that supersedes the
old one, set the old one's status to `Superseded by ADR-NNNN`, and update the spec.

| ADR | Title | Status |
|---|---|---|
| [0001](0001-compile-to-c-via-sir.md) | Compile to C11 through an own IR (SIR) | Superseded by 0130 |
| [0002](0002-arc-memory-model.md) | ARC memory model with value and reference types | Accepted (refined by 0027) |
| [0003](0003-static-typing-and-generics.md) | Static typing, local inference, monomorphized generics | Accepted (refined by 0032) |
| [0004](0004-class-model.md) | Class model: single inheritance, interfaces, no open/final | Accepted (refined by 0027, 0029, 0031) |
| [0005](0005-result-error-handling.md) | Errors as values with `Result` and `?` | Accepted (refined by 0031, 0033) |
| [0006](0006-no-null-option.md) | No null; `Option<T>` only | Accepted |
| [0007](0007-mutability-const-var.md) | Mutability with `const` / `var` | Accepted (amended by 0028; refined by 0049) |
| [0008](0008-concurrency-deferred.md) | Single-threaded MVP; Rust-style concurrency later | Accepted (superseded in part by 0045) |
| [0009](0009-ffi-and-unsafe.md) | Rust-style FFI and `unsafe` | Accepted (refined by 0026) |
| [0010](0010-modules-and-packages.md) | File-as-module, logical imports, packages | Accepted (amended by 0024, 0025; manifest superseded by 0040; modules superseded by 0111) |
| [0011](0011-surface-syntax.md) | Surface syntax | Accepted (refined by 0035) |
| [0012](0012-closures.md) | Closures capture by value, read-only | Accepted (refined by 0033) |
| [0013](0013-primitive-semantics.md) | Semantics of primitives and `String` | Accepted (refined by 0034, 0050) |
| [0014](0014-mvp-scope.md) | MVP scope: F0 + F1 + F2, desktop only | Accepted (refined by 0049) |
| [0015](0015-compiler-architecture-and-toolchain.md) | Compiler architecture and C toolchain | Accepted (refined by 0044) |
| [0016](0016-engineering-process.md) | Testing, quality gates, conventions and license | Accepted (refined by 0036) |
| [0017](0017-resolution-of-open-questions-q1-q11.md) | Resolution of open questions Q1–Q11 | Accepted (refined by 0034; Q2 superseded in part by 0121) |
| [0018](0018-windows-c-toolchain.md) | Windows C toolchain: official LLVM (MSVC target), MinGW clang tolerated | Accepted (refined by 0036, 0044; MinGW superseded by 0130) |
| [0019](0019-prelude-and-printing.md) | Prelude and printing | Accepted (refined by 0037; printing superseded by 0116) |
| [0020](0020-expressions-bindings-and-build-modes.md) | Operators, bindings, control flow, interpolation and build modes | Accepted |
| [0021](0021-structs-and-fixed-arrays.md) | Structs, methods and fixed arrays | Accepted (amended by 0028) |
| [0022](0022-enums-match-option-result.md) | Enums, `match`, `Option`/`Result` and `?` | Accepted (patterns amended by 0125) |
| [0023](0023-string-api-and-panic.md) | The `String` API, `StringBuilder` and `panic` | Accepted |
| [0024](0024-modules-imports-and-visibility.md) | Modules, imports, visibility and the entry point | Accepted (amended by 0025; refined by 0037; files of modules superseded by 0065; modules and visibility superseded by 0111) |
| [0025](0025-single-pub-visibility.md) | A single `pub` visibility, without `pub(pkg)` | Superseded by 0111 |
| [0026](0026-ffi-details.md) | FFI details: pointers, `unsafe`, `std::ffi` and exports | Accepted (refined by 0043) |
| [0027](0027-classes-and-arc.md) | Classes, construction, ARC objects and `weak` references | Accepted (refined by 0030, 0035, 0096) |
| [0028](0028-inferred-self-mutation.md) | `self` without `var`: methods that modify `self` are inferred | Accepted |
| [0029](0029-inheritance.md) | Inheritance: construction, overriding, subtyping and dispatch | Accepted |
| [0030](0030-weak-references.md) | Weak references: initialization, scope and runtime | Accepted |
| [0031](0031-interfaces.md) | Interfaces: fields, implementation, interface values and `Error` | Accepted (completed by 0032; refined by 0094) |
| [0032](0032-generics.md) | Generics: type arguments, inference, bounds and monomorphization | Accepted (refined by 0034) |
| [0033](0033-closures-details.md) | Closures: arrow functions, function values and their representation | Accepted |
| [0034](0034-collections-and-iterators.md) | Collections, iterators, and equality, order and hashing | Accepted |
| [0035](0035-explicit-self-in-initializers.md) | Initializers declare `self` | Accepted |
| [0036](0036-sanitizers-and-the-reference-zoo.md) | Sanitizers and the reference "zoo" program | Accepted |
| [0037](0037-standard-library-env-io-process.md) | The standard library: `std::env`, `std::io` and `std::process` | Accepted |
| [0038](0038-file-system-and-paths.md) | `std::fs` and `std::path` | Accepted |
| [0039](0039-time-and-commands.md) | `std::time` and `std::process::Command` | Accepted (refined by 0047) |
| [0040](0040-nova-package-manager.md) | Nova, the package manager | Accepted (Q118 name rule superseded by 0124) |
| [0041](0041-dependencies-by-path.md) | Dependencies by path | Accepted |
| [0042](0042-library-outputs-and-linking-c.md) | Library outputs and linking C | Accepted (refined by 0044) |
| [0043](0043-cross-compilation.md) | Cross-compilation to Android and iOS | Accepted (Q154 superseded in part by 0122) |
| [0044](0044-c-toolchains.md) | C toolchains: MSVC `cl` best-effort, no `zig cc`, and the F3 acceptance program | Accepted (refined by 0067; `cl` and gcc superseded by 0130) |
| [0045](0045-threads-and-send.md) | Threads and `Send` | Accepted (refined by 0046, 0047, 0048; Q175 superseded by 0110) |
| [0046](0046-mutex-and-atomics.md) | `std::sync`: `Mutex` and atomics | Accepted |
| [0047](0047-channels-and-thread-utilities.md) | Channels and thread utilities | Accepted |
| [0048](0048-async-await.md) | `async`/`await`, for phase F6 | Accepted (not implemented; moved to F7 by 0057, to F8 by 0063) |
| [0049](0049-self-hosting-plan-and-language-prerequisites.md) | The self-hosting plan, module-level constants, `include_str`, `if let` and `while let` | Accepted (refined by 0050 and 0076; Q214 superseded by 0067, Q222 by 0104) |
| [0050](0050-lexer-port-and-token-dumps.md) | The lexer port, token dumps and `char::from_u32` | Accepted (refined by 0051) |
| [0051](0051-parser-port-and-ast-dumps.md) | The parser port and AST dumps | Accepted (refined by 0052) |
| [0052](0052-resolver-port-and-resolution-dumps.md) | The resolver port and resolution dumps | Accepted (refined by 0053) |
| [0053](0053-type-checker-port-and-type-dumps.md) | The type checker port and type dumps | Accepted (refined by 0054) |
| [0054](0054-lowering-and-c-generation-port.md) | The lowering and C generation port | Accepted (refined by 0055) |
| [0055](0055-driver-and-cli-port.md) | The driver and CLI port | Accepted (refined by 0056; Q277 superseded by 0061) |
| [0056](0056-bootstrap-and-acceptance.md) | The bootstrap and the acceptance of F5 | Accepted |
| [0057](0057-editor-tooling-and-independence-from-rust.md) | Editor tooling and independence from Rust (phase F6) | Accepted (refined by 0058) |
| [0058](0058-language-server.md) | The language server | Accepted (refined by 0059, 0062) |
| [0059](0059-language-server-paths-and-semantic-tokens.md) | Paths and semantic tokens in the language server | Accepted |
| [0060](0060-driver-parity-for-nova.md) | The pivot without Rust, and the driver for Nova | Accepted (refined by 0064, 0066, 0067) |
| [0061](0061-terminals.md) | Terminals: `io::is_terminal` and colored diagnostics in `sagc` | Accepted |
| [0062](0062-language-server-std-sources-and-lone-files.md) | The language server on the standard library and on lone files | Accepted (Q338 refined by 0067) |
| [0063](0063-distribution-phase-and-roadmap-v2.md) | Distribution as phase F7, and the roadmap v2 of a game engine | Accepted (refined by 0068 and 0076; Q342 superseded by 0084) |
| [0064](0064-nova-in-sagitario.md) | Nova in Sagitario | Accepted (refined by 0066) |
| [0065](0065-module-directories.md) | Modules with submodules in `mod.sag` | Accepted (Q349-Q351 superseded by 0111) |
| [0066](0066-test-harness-in-sagitario.md) | The test harness in Sagitario | Accepted |
| [0067](0067-bootstrap-from-the-seed.md) | The bootstrap from the seed, and retiring Rust | Accepted (Q363, Q364 and Q371 superseded by 0107) |
| [0068](0068-releases-and-distribution.md) | Releases and distribution | Accepted (completed by 0069 and 0071; Q387 refined by 0070) |
| [0069](0069-installers.md) | Installers | Accepted |
| [0070](0070-nova-update-self.md) | `nova update self` | Accepted |
| [0071](0071-vscode-extension-with-the-releases.md) | The VS Code extension with the releases | Accepted |
| [0072](0072-async-await-increments.md) | `async`/`await`: increments and tasks | Accepted (refined by 0073, 0074, 0075) |
| [0073](0073-spawn-blocking.md) | `task::spawn_blocking` | Accepted |
| [0074](0074-async-methods-generics-and-values.md) | `async` methods, generic `async fn` and `async fn` as values | Accepted |
| [0075](0075-f8-acceptance.md) | The acceptance of F8 | Accepted |
| [0076](0076-std-math-and-methods-of-numbers.md) | `std::math` and the methods of numbers | Accepted (refined by 0077, 0080) |
| [0077](0077-std-math-powers-and-logarithms.md) | Powers, roots and logarithms in `std::math` | Accepted |
| [0078](0078-ffi-without-c-shims.md) | A complete FFI: C libraries without C shims | Accepted (Q475 superseded in part by 0122) |
| [0079](0079-references-and-borrowing.md) | References and borrowing in parameters | Accepted |
| [0080](0080-std-math-trigonometry.md) | Trigonometry in `std::math` | Accepted |
| [0081](0081-operator-overloading.md) | Operator overloading through interfaces | Accepted (refined by 0094) |
| [0082](0082-format-strings.md) | Format strings `f"..."` | Accepted |
| [0083](0083-global-state.md) | Global state: `static`, `static var` and `@thread_local` | Accepted |
| [0084](0084-a-complete-language-and-the-engine-apart.md) | Roadmap v2: a complete language, with the game engine as a project apart | Accepted (Q545 superseded by 0102) |
| [0085](0085-conditional-compilation-and-std-time.md) | Conditional compilation with `@cfg`, and `std::time` in Sagitario (S1) | Accepted |
| [0086](0086-c-globals-and-std-io.md) | C's global variables in the FFI, and `std::io` in Sagitario (S1) | Accepted |
| [0087](0087-atomic-storage-and-std-sync.md) | Atomic storage for the standard library, and `std::sync` and `std::thread` in Sagitario (S1) | Accepted (Q566 and Q569 amended by 0126) |
| [0088](0088-bitwise-operators-and-integer-methods.md) | Bitwise operators, shifts and the integer methods of spec 2 (S2) | Accepted |
| [0089](0089-display-debug-and-format-specifiers.md) | `Display`, the debug form of values, and format specifiers (S2) | Accepted |
| [0090](0090-benchmarks.md) | A suite of benchmarks against other languages, and `std::hint::black_box` (S2) | Accepted |
| [0091](0091-fewer-reference-counts.md) | Fewer reference counts: an optimization pass over SIR (S2) | Accepted |
| [0092](0092-tuples.md) | Tuples: types, values, patterns and their interfaces (S2) | Accepted |
| [0093](0093-everyday-methods.md) | The everyday methods of the standard library (S2) | Accepted (refined by 0097) |
| [0094](0094-conversions-and-defaults.md) | Conversions, defaults, generic `min` and `max`, and indexing (S2) | Accepted |
| [0095](0095-collections.md) | The collections of Rust's std, `Iterable` and `FromIterator` (S2) | Accepted |
| [0096](0096-streams-files-and-drop.md) | Streams, files and `Drop` (S2) | Accepted |
| [0097](0097-processes-and-environment.md) | Processes and the environment (S2) | Accepted |
| [0098](0098-locks-orderings-and-threads.md) | Lock guards, condition variables, atomic orderings and threads (S2) | Accepted |
| [0099](0099-associated-and-composite-constants.md) | Associated constants and composite constants (S2) | Accepted |
| [0100](0100-networking.md) | Networking: addresses, TCP and UDP sockets (S2) | Accepted |
| [0101](0101-the-rest-of-s2.md) | The rest of S2: numbers, ranges, pointers, paths, hashing, operators and formats | Accepted |
| [0102](0102-binding-generation-before-the-core.md) | Binding generation before the core in Sagitario | Accepted |
| [0103](0103-build-scripts-and-binding-generation.md) | Build scripts and binding generation (S4) | Accepted |
| [0104](0104-include-str-as-a-macro.md) | `include_str!` instead of `include_str` | Accepted |
| [0105](0105-c-types-at-the-ffi-boundary.md) | C's own types at the FFI boundary, for callbacks | Accepted |
| [0107](0107-a-seed-per-host.md) | A seed for each host | Accepted |
| [0108](0108-link-names.md) | Link names | Accepted |
| [0109](0109-language-server-members.md) | What the language server knows of members | Accepted |
| [0110](0110-the-core-in-sagitario.md) | The core in Sagitario | Accepted (Q788 superseded by 0127) |
| [0111](0111-modules-as-rust.md) | Modules as Rust's | Accepted |
| [0112](0112-language-server-packages-and-inlay-hints.md) | The language server sees packages as Nova builds them, and shows inferred types | Accepted |
| [0113](0113-the-editor-catches-up.md) | Faded files outside the program, and the C types in completion | Accepted |
| [0114](0114-type-aliases.md) | Type aliases | Accepted |
| [0115](0115-libraries-and-binaries.md) | A library and programs in one package | Accepted |
| [0116](0116-printing-macros.md) | Printing and formatting are macros, as Rust's | Accepted |
| [0117](0117-macro-rules.md) | `macro_rules!`, as Rust's | Accepted |
| [0118](0118-the-formatter.md) | The formatter, `sag fmt`, as rustfmt | Accepted |
| [0119](0119-linking-for-apple-and-raw-arguments.md) | Objective-C sources, frameworks, linker arguments and arrays of arrays in C layouts | Accepted |
| [0120](0120-engine-language-features.md) | Instances as C pointers, packed and aligned layouts, `is` and `as`, `TypeId`, and running tasks per frame | Accepted (Q844 and Q845 refined by 0123) |
| [0121](0121-decorators-and-cpp-sources.md) | Decorators, `std::reflect`, and C++ sources in Nova | Accepted |
| [0122](0122-callbacks-protected-simd-and-packages.md) | Callbacks on the main thread, `pro` members, `std::simd`, sandboxed packages and `nova package` | Accepted |
| [0123](0123-plugins.md) | Plugins: dynamic libraries sharing the runtime, `TypeId` and classes across binaries, and the reflection of all fields | Accepted |
| [0124](0124-package-names-with-hyphens.md) | Package names with hyphens | Accepted |
| [0125](0125-struct-patterns.md) | Struct patterns | Accepted |
| [0126](0126-atomic-statics-and-panics-in-the-core.md) | Atomic statics, and panics in the core | Accepted |
| [0127](0127-the-order-of-the-core.md) | The order of the core's parts | Accepted |
| [0128](0128-counts-by-object.md) | Reference counts chosen by object | Accepted |
| [0129](0129-the-core-complete.md) | The core complete: what stays C, floats, `black_box`, and no runtime source | Accepted |
| [0130](0130-an-llvm-backend.md) | An LLVM backend, as Rust's, replacing C | Accepted |
| [0131](0131-llvm-in-the-toolchain.md) | L1: LLVM in the toolchain, as a submodule built by CI | Accepted |

## Template

```markdown
# NNNN. Title

- Status: Proposed | Accepted | Superseded by ADR-NNNN
- Date: YYYY-MM-DD

## Context
## Decision
## Alternatives considered
## Consequences
```
