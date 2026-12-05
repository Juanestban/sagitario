# 0122. Callbacks on the main thread, `pro` members, `std::simd`, sandboxed packages and `nova package`

- Status: Accepted
- Date: 2026-12-05
- Supersedes: Q475 of [ADR-0078](0078-ffi-without-c-shims.md) in part (only `@any_thread`
  callbacks make the counts atomic); Q154 of [ADR-0043](0043-cross-compilation.md) in part
  (`nova package` builds a program for iOS); the absence of `protected` in
  [docs/spec/04-classes.md](../spec/04-classes.md) (deferred since the MVP)

## Context

Luna Engine needs the rest of docs/requirements-engine.md, R10 and R13:

- **R10.** Using an `extern "C" fn` as a value made every reference count atomic, since C may call
  it from a thread of its own. Every sokol program passes callbacks. Measured on 20000 instances
  over 6000 frames (release, Apple M4): 0.78 s with plain counts, 1.55 s with atomic ones. Rust
  makes the choice per value (`Rc` or `Arc`, checked by `Send`); C# has a garbage collector. Game
  engines whose objects are not thread-safe, as Unity and Godot, check at run time that their API
  is called on the main thread.
- **R13.** `protected` members for the base classes of the engine; SIMD types for math and
  skinning; installable apps for Android and iOS; and restricting what downloaded game code may
  do, as s&box whitelists the APIs of its games.

## Decision

| # | Topic | Decision |
|---|---|---|
| Q852 | `@any_thread` | `@any_thread` before an `extern "C" fn` says C may call it from threads of its own (an audio callback). Only using an `@any_thread` function as a value makes the counts of the program atomic. Elsewhere, or with arguments, it is `E0105`. |
| Q853 | Other callbacks | The other `extern "C" fn`s of a program whose counts are plain check, when they start, that they run on the thread of `main`; otherwise they panic (`the extern "C" fn `name` was called from a thread the program did not start; mark it `@any_thread`...`), as Unity checks its API. A library without `main` checks nothing. Threads the program starts with `std::thread` make the counts atomic, as before, and then nothing is checked. |
| Q854 | `pro` | `pro`, as C#'s `protected`, before a field, a method or the initializer of a class: visible in the class and its subclasses, at any depth, and nowhere else (`E0205`). It is a contextual keyword, an ordinary name elsewhere (`const pro = 3`). |
| Q855 | Rules of `pro` | Static functions, constants and members of structs and enums cannot be `pro` (`E0100`). An `override` of a `pro` method is `pro`, and one of a `pub` method `pub` (`E0327`); an abstract method may be `pro`. A `pro` method cannot implement an interface (`E0329`). A `pro` initializer builds instances only from subclasses, as an abstract base. |
| Q856 | `std::simd` | `f32x4`, `f32x8`, `f64x2`, `f64x4`, `i32x4`, `i32x8`, `u32x4` and `u32x8`, as Rust's `std::simd`: `splat`, `from_array`, `to_array`, `LANES`, `+ - * /` lane by lane, `*` by a scalar, unary `-`, indexing, `sum`, `min`, `max`, `abs` and `sqrt`. Integer lanes wrap. They are structs of a fixed array written in Sagitario, compiled to loops C compilers vectorize: strict C11, without vector extensions of compilers. |
| Q857 | Sandboxed packages | `sandbox = true` in `[package]`, or `nova build/run/check --sandbox`, sandboxes the package and its dependencies, but those named by `--trust <name>` (the engine that loads it). Their code cannot use `unsafe` blocks, declare `unsafe` functions, C functions, `extern "C" fn` or `@export`, import `std` itself, or name `std::env`, `std::ffi`, `std::fs`, `std::net`, `std::process` and `std::thread` (`E0213`). It is checked when compiling. |
| Q858 | `nova package` | `nova package --target <android or iOS target>` builds an installable app, as cargo-apk and cargo-mobile2, since Cargo has none. Android: the package's library, built as `lib<name>.so`, in a signed APK whose `NativeActivity` loads it (its `ANativeActivity_onCreate` starts the app), with the SDK's aapt, zipalign and apksigner, and the debug key of Android Studio. iOS: the package's program in `<name>.app` with an `Info.plist`, signed ad hoc for the simulator, or with `--sign <identity>` and the entitlements of `--profile <file.mobileprovision>` for devices. The identifier is `org.sagitario.<name>`. `nova build` still builds only libraries for iOS. |

## Alternatives considered

- **`Rc` and `Arc` as Rust**: per value, but every class, `List` and closure would need two kinds,
  and every API a choice.
- **A setting of the package for atomic counts**: one more option, which a library cannot know.
- **`protected` as the keyword**: `pro` keeps the three letters of `pub` and `prv`.
- **SIMD as primitive types or with clang's `vector_size`**: compiler extensions, which the
  generated C does not use; the C compilers vectorize the loops of fixed arrays in release builds.
- **A sandbox by a list of allowed functions, as s&box**: the list would follow every change of
  `std`; denying the modules that leave the program is shorter, and the engine gives the rest.
- **An Xcode project for iOS** (R13's first idea): needs Xcode's project format; a `.app` is a
  directory, and Xcode can still link the library.

## Consequences

- sokol programs keep plain counts; a callback called from another thread is a clear panic, not a
  data race.
- The engine's base classes keep their internals `pro`.
- A sandbox also checks the dependencies of a game, so it cannot reach the machine through one of
  them; `include_str!` and `env!` still read at compile time.
- `nova package` for Android is not tested in CI, which has no Android SDK; for iOS devices it
  needs a provisioning profile.
