# 0123. Plugins: dynamic libraries sharing the runtime, `TypeId` and classes across binaries, and the reflection of all fields

- Status: Accepted
- Date: 2026-12-05
- Refines: Q845 of [ADR-0120](0120-engine-language-features.md) (the value of a `TypeId`) and
  Q844 (how `is` and `as` test the class)

## Context

R11 of docs/requirements-engine.md: s&box recompiles the game when a file is saved and keeps
the scene. For Luna, the game builds as a dynamic library that the engine loads, and loads
again after a change, carrying the state of its instances. Until now nothing of Sagitario could
cross between two binaries:

- each binary had its own runtime, so a `String`, a `List` or an instance from a library was
  freed by an allocator and counted by counters that were not the program's;
- `is` and `as` compared the `drop` function of an instance with those of the classes the
  binary knew, so an instance created by a library was of no class of the program;
- a `TypeId` hashed numeric ids of one compilation, which differ in another;
- the statics of a package both binaries use (the engine's registries) existed twice;
- a program could read only the decorated fields of a class.

Rust shares its runtime and its dependencies through `dylib` crates; .NET loads assemblies into
one runtime, and s&box carries the state with reflection.

## Decision

| # | Topic | Decision |
|---|---|---|
| Q859 | `TypeId` | `TypeId` hashes the name of the type as every compilation spells it: the package (`--name` for the one being compiled, the dependency's name otherwise, `std`, `prelude`), its modules and the type's name, with its type arguments: `luna::scene::Component`. Two binaries built from the same packages agree on it. |
| Q860 | Classes at run time | Every instance points to a description of its class, with its `TypeId`, its parent's description and its name. `is` and `as` walk the parents comparing `TypeId`s, so an instance a plugin created is of the classes of the program loading it. |
| Q861 | Plugins | `[lib] outputs = ["plugin"]` (`sag build --plugin`) builds a dynamic library without a runtime: it uses that of the program loading it, built with `plugin-host = true` in `[package]` (`--plugin-host`), and the program's statics of the standard library and of the dependencies, which a plugin host exports and keeps for every module of `std`. The plugin's own package keeps its statics. A plugin and its host count references atomically, since they share their objects. The plugin's dependencies must be dependencies of the host, built from the same sources. A plugin exports `sag_plugin_start`, which runs its decorators when the host calls it after loading it. Plugins are not supported on Windows yet (a DLL cannot leave its symbols to the program loading it). |
| Q862 | Reflection of all fields | `reflect::class_of(instance) -> Class` is the class of an instance when the program runs, and `reflect::fields(instance) -> List<Field>` all its fields, those of its parents first, which `reflect::get` and `reflect::set` read and write. They take a class instance or an interface value (`E0300`). The classes of a program that calls them, and of every plugin, describe all their fields. |

## Alternatives considered

- **Shared dependencies as dynamic libraries of their own**, as Rust's `dylib` (the first
  proposal): the engine, the game and the runtime would be three libraries with stable symbols
  for every function. The host exporting the runtime and the statics gives the same one copy of
  them, while each binary keeps its own copy of the functions, which are the same code.
- **A runtime as a shared library**: one more file to install next to every program.
- **`TypeId` from ids of the compilation, with a table mapping them when loading**: every
  boundary would need the table.
- **Comparing the names of classes as text in `is`**: slower than comparing two integers.

## Consequences

- The engine loads a game with `std::ffi::Library`, calls `sag_plugin_start`, and receives its
  instances through `extern "C" fn`s and `mem::into_raw`. To reload, it loads the new library
  from a new path (a library is never unloaded), creates the new instances, and carries the
  values of the fields of the old ones with `reflect::fields`, matching them by name and type.
- Values a plugin created keep pointing into it (its methods, its string literals): it must
  stay loaded while they live, which loading each version from a new path ensures.
- Every instance is one pointer larger.
- A plugin host compiles every module of `std`, and plugins and their hosts lose R10's plain
  counts; a game shipped without plugins keeps them.
- Linux was not tested yet, only macOS; Windows reports an error.
