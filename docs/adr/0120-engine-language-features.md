# 0120. Instances as C pointers, packed and aligned layouts, `is` and `as`, `TypeId`, and running tasks per frame

- Status: Accepted
- Date: 2026-12-04

## Context

Luna Engine, on sokol, needs four things the language lacked (docs/requirements-engine.md, R4,
R5, R6 and R8):

- sokol passes the context of its callbacks as `void *user_data`, and a class instance could not
  become a pointer (`E0305`).
- `sokol-shdc` writes uniform blocks as structs under `#pragma pack(1)` aligned to 16 bytes, and
  the descriptions of shaders as `static inline` functions, which have no symbol. `bindgen` made
  the structs opaque and left the functions out.
- An engine finds components by their class, as s&box's `GetComponent<T>()`, and keeps systems
  by type. The spec said: "There is no downcast in the MVP."
- Components run `async` code that advances with the frames, and `task::block_on` blocks.

## Decision

| # | Topic | Decision |
|---|---|---|
| Q841 | Instances as pointers | `std::mem` has `into_raw(object) -> *mut c_void`, `unsafe from_raw<T>(pointer) -> T` and `unsafe borrow_raw<T>(pointer) -> T`, for class instances only, as Rust's `Rc::into_raw` and `Rc::from_raw`. `into_raw` gives a pointer holding one reference of the instance, which lives at least while the pointer holds it. `from_raw` gives that reference back: the pointer must not be used after it. `borrow_raw` gives a new reference and leaves the pointer's, for callbacks C calls many times. `T` comes from the type argument or the expected type. Any other type is `E0300`; without `unsafe`, `E0323`. |
| Q842 | Packed and aligned layouts | `@repr(C, packed)` lays out the fields of a struct or a union without padding, as C's `#pragma pack(1)`, which the generated C writes, since C11 has no packed structs. `@repr(C, align(N))`, with `N` a power of two from 1 to 8192, aligns the struct to at least `N` bytes, as C11's `_Alignas` on its first field, and its size is a multiple of that alignment. A struct cannot be both (`E0105`, as Rust's E0587): `#pragma pack` caps `_Alignas`. Neither `&` nor `&mut` lends a field of a packed struct, or an element of one, since it may be misaligned (`E0340`); `&raw const` and `&raw mut` take its address for C. |
| Q843 | `bindgen` | A record under `#pragma pack(1)` or `__attribute__((packed))` is `@repr(C, packed)`, and one with `__attribute__((aligned(N)))` or `__declspec(align(N))` is `@repr(C, align(N))`. A record both packed and aligned is `align(N)` when packing moves no field and adds no size, as in `sokol-shdc`'s uniform blocks, and opaque otherwise. `#pragma pack(2)` to `pack(4)` and fields with an alignment of their own stay opaque. `Builder::wrap_static_fns(true)` declares the `static` functions the headers define, through C wrappers named `name__extern` as Rust's bindgen names them, written to `wrap_static_fns_path(file)` (by default `bindgen_static_wrappers.c` in `OUT_DIR`); `Bindings::static_wrappers` is that file, which the build script links with `nova::link-source=`. |
| Q844 | `is` and `as` of classes | `value is Class` is a `bool`: whether the class of the instance is `Class` or one of its subclasses. `value as Class` is an `Option<Class>` holding the instance when it is one, as C#'s `is` and `as`. `value` is a class instance or an interface value; `Class` is a class, with its type arguments. Testing for an interface, a value of another type, or two classes neither of which extends the other is `E0305`. `is` is a contextual keyword: after an expression it is the operator, with the precedence of `as`, and elsewhere an ordinary name. |
| Q845 | `TypeId` | `std::any::TypeId::of<T>()` is the identity of `T`, with its type arguments: equal for the same type, different for others, and a key of `Map` (`Hash`). It is a 64-bit hash of the type, as Rust's. |
| Q846 | Tasks per frame | `task::run_until_stalled() -> bool` runs the tasks of the thread that can go on and the timers due when it is called, without waiting, and returns whether tasks, timers or `spawn_blocking` jobs are left. Inside a task it panics, as `block_on`. A task is started by calling its `async fn`, as before. |

## Alternatives considered

- **Methods instead of operators for downcasts** (`c.downcast<Rigidbody>()`): no new keyword.
  The operators read as C#, where s&box's components come from.
- **Testing interfaces with `is`**: it needs the interfaces of every class when the program runs,
  and the components of an engine are classes.
- **A class identifier in every object for `is`**: one more word per object. The function that
  destroys an object is already its class's own, so `is` compares it, with no runtime change.
- **`TypeId::of_val(value)`**: the class of an instance is tested with `is`; a type kept in a map
  comes from the generic function that adds the value, `TypeId::of<T>()`.
- **Packed and aligned together**: C11 cannot write it, and the attributes of each C compiler
  disagree on it.
- **`retain` and `release` of instances**: the spec of F2 mentions them; a pointer that holds a
  reference is harder to misuse than counts changed by hand.

## Consequences

- An engine on sokol passes itself as `user_data` with `mem::into_raw`, and its callbacks reach it
  with `mem::borrow_raw`.
- The bindings `bindgen` writes for `sokol-shdc`'s headers compile without editing, and the
  program fills uniform blocks and calls `triangle_shader_desc(backend)`.
- `GetComponent<T>()` is `components.find((c) => c is T)` and `as T`; systems are kept in
  `Map<TypeId, ...>`.
- The frame callback calls `task::run_until_stalled()`.
