# 0121. Decorators, `std::reflect`, and C++ sources in Nova

- Status: Accepted
- Date: 2026-12-05
- Supersedes: Q2 of [ADR-0017](0017-resolution-of-open-questions-q1-q11.md) in part (the set of
  attributes is no longer closed: names that are not the compiler's are decorators)

## Context

Luna Engine needs two more things (docs/requirements-engine.md, R7 and R9):

- In s&box, `[Property]` shows a field in the editor and saves it in the scene, and `[Sync]`
  replicates it. Both are attributes that code reads with reflection. Sagitario's attributes were
  a closed set, and a program could not reach its fields by their names.
- Several libraries an engine binds are C++ behind a C interface: Dear ImGui through `cimgui`,
  Yoga, RmlUi, litehtml and Jolt. Nova compiled C and Objective-C only.

## Decision

| # | Topic | Decision |
|---|---|---|
| Q847 | Decorators | As in TypeScript, a decorator is a function of the program: `@decorator fn name(target: reflect::Field, ...)`. Its first parameter is a `reflect::Class`, a `reflect::Field` or a `reflect::Method`, which says what it decorates. It returns nothing, and is not generic, `async`, `unsafe` or `extern "C"` (`E0105`). Its name has any form (`Property`, `sync`). |
| Q848 | Applying them | `@name` or `@name(args)`, with a path (`@editor::property`), before a class, a field of a class or a method of a class, as many as wanted, separated by spaces or lines. The arguments are any expressions, checked against the parameters after the first. A name that is an attribute of the compiler (`cfg`, `decorator`, `default`, `deprecated`, `export`, `link_name`, `macro_export`, `repr`, `test`, `thread_local`) is that attribute. A decorator elsewhere, on a generic class, or a function not marked `@decorator` are errors (`E0105`); a decorator of fields on a class, or of another kind, too. |
| Q849 | When they run | Before `main`, once per decorated class, field or method, as s&box registers the attributes of its types when it loads them and TypeScript runs decorators when it loads a module: the classes in the order they are declared, and in each the decorators of the class, then those of its members in order. They observe only: a decorator does not replace what it decorates. A library without `main`, used from C, runs none. |
| Q850 | `std::reflect` | `Class` has `name()` and `type_id()`; `Method` has `name()` and `owner()`; `Field` has `name()`, `owner()`, `type_id()`, `type_name()` and `is_mutable()`. `reflect::get<T>(field, instance) -> Option<T>` reads the field from an instance or interface value whose class is the field's class or a subclass, when `T` is its type, and `reflect::set(field, instance, value) -> bool` writes a `var` field the same way; otherwise `None` and `false`. `T` comes from the type argument or the expected type. Other instances are `E0300`; `weak` fields give `None` and `false`. |
| Q851 | C++ sources | `sources` and `nova::link-source=` take `.cpp`, `.cc` and `.cxx`, compiled as C++20 by the C compiler (`-x c++ -std=c++20`, or `/TP /std:c++20 /EHsc` with `cl`), with exceptions. A program with C++ sources links the standard library of C++: libc++ on Apple's systems and Android, libstdc++ elsewhere, MSVC's by itself; clang also links the C++ part of the sanitizers. |

## Alternatives considered

- **Attributes as types read with reflection** (C#'s `[Property]` as a class): metadata only, and
  every use needs a loop over the fields. A function receives what it decorates and keeps it where
  the program wants, as TypeScript's.
- **A loop over the fields at compile time** (Zig's `inline for`): typed and without run-time
  cost, but it needs code executed by the compiler.
- **Procedural or derive macros**: the compiler would compile and run code of the program.
- **Decorators that replace methods** (TypeScript's `@logged`): every call would go through a
  pointer.
- **Running decorators on the first use of a class**: lazy, but the order of registration would
  depend on what the program does first.
- **A configurable C++ standard**: C++20 builds the libraries above, Yoga 3 needs it, and one
  standard keeps Nova without options.
- **Objective-C++ (`.mm`)**: not needed by sokol, which uses `.m`.

## Consequences

- An editor keeps the `reflect::Field`s its `@Property` receives, shows and changes their values
  with `reflect::get` and `reflect::set`, and saves them by `name()`.
- Decorated fields get two C functions each, which check the class and the type; undecorated
  types cost nothing.
- `cimgui`, Yoga, RmlUi and Jolt build from their sources in a package.
