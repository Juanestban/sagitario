# 10. Foreign function interface (F1)

Rationale: [ADR-0009](../adr/0009-ffi-and-unsafe.md), [ADR-0026](../adr/0026-ffi-details.md),
[ADR-0078](../adr/0078-ffi-without-c-shims.md),
[ADR-0103](../adr/0103-build-scripts-and-binding-generation.md).

The C ABI is how Sagitario talks to operating systems and how mobile hosts (Swift, Kotlin
via JNI) will call Sagitario code.

```sag
use std::ffi::{c_char, c_int, CString};

extern "C" {
  fn puts(text: *const c_char) -> c_int;
}

fn main() {
  const text = CString::new("hello from C").unwrap();
  unsafe { puts(text.as_ptr()); }
}
```

## Importing C functions

- Functions declared in `extern "C" { ... }` can only be called inside an `unsafe` block.
  Their names are their C symbols, unless given by `@link_name` (below); each one may be `pub`,
  like any function.
- A C function may be declared in several blocks, always with the same signature.
- Parameters and results must be FFI-safe (below); a function returning `()` returns `void`.
- The C standard library is always linked. A package links other C libraries and C sources
  with `[link]` in its `Nova.toml` (F3, [Nova](../nova.md#linking-c)).

## Link names

Rationale: [ADR-0108](../adr/0108-link-names.md) (Q770-Q773).

```sag
extern "C" {
  @link_name("abs")
  fn absolute(value: c_int) -> c_int;

  @cfg(all(target_os = "macos", target_arch = "x86_64"))
  @link_name("readdir$INODE64")
  fn readdir(dir: *mut c_void) -> *const u8;
}
```

- `@link_name("symbol")` before a function or a global of an `extern "C"` block gives its C
  symbol: Sagitario code uses the declared name, and the linker sees the symbol. It is written
  once, with one string, and nowhere else (`E0105`); an `extern "C" fn` chooses its symbol with
  `@export`.
- The symbol follows the rules of [C symbols](#c-symbols), and may also hold `$` after its first
  character, as Apple's variants of its C library do (`readdir$INODE64`, `realpath$DARWIN_EXTSN`).
  A symbol holding `$` needs clang or gcc: C cannot name it, so the generated C declares it with an
  assembler label, and other C compilers (MSVC `cl`) stop.
- A symbol declared under several names, with or without `@link_name`, is one C function: every
  declaration has the same signature (`E0208`).

## Variadic functions

Rationale: [ADR-0103](../adr/0103-build-scripts-and-binding-generation.md) (Q720).

```sag
extern "C" {
  fn printf(format: *const c_char, ...) -> c_int;
}

const format = CString::new("%s is %d\n").unwrap();
const name = CString::new("Ada").unwrap();

unsafe { printf(format.as_ptr(), name.as_ptr(), 36); }
```

- A function of an `extern "C"` block may end its parameters with `...`, after at least one
  (`E0100`): it is a variadic C function, as Rust's. A call passes its parameters, then any number
  of extra arguments (fewer than its parameters is `E0301`).
- Each extra argument keeps its own type, which must be FFI-safe (`E0322`) and one C passes as it
  is: C promotes `i8`, `i16`, `u8`, `u16`, `bool`, `f32` and enums of those representations, so
  they are errors (`E0322`) whose help gives the cast, `as c_int`, `as c_uint` or `as f64`. An
  integer literal is an `i32`, and a float literal an `f64`.
- A variadic function is called directly: it is not a function pointer (`E0322`), and the type of
  a function pointer cannot end in `...` (`E0100`). Sagitario code cannot define one (`E0100`).
- The same C function declared with and without `...` has two different signatures (`E0208`).

## Exporting functions

```sag
@export("demo_add")
extern "C" fn add(a: i32, b: i32) -> i32 { a + b }
```

- `extern "C" fn` gives a function the C ABI and exports it under its own name, or under the
  symbol given by `@export("symbol")`. Its parameters and result must be FFI-safe. Sagitario
  code calls it like any other function.
- A library package builds into a static and a dynamic library that export these functions,
  with a C header declaring them (F3, [Nova](../nova.md#library-outputs)).

## Function pointers

Rationale: [ADR-0078](../adr/0078-ffi-without-c-shims.md) (increment 1).

```sag
extern "C" {
  fn qsort(base: *mut c_void, count: usize, size: usize, compare: extern "C" fn(*const c_void, *const c_void) -> c_int);
}

extern "C" fn by_value(a: *const c_void, b: *const c_void) -> c_int { ... }

unsafe { qsort(numbers.as_mut_ptr() as *mut c_void, numbers.len(), 4, by_value); }
```

- `extern "C" fn(A, B) -> R` is the type of a C function pointer, and
  `unsafe extern "C" fn(A, B) -> R` that of one that needs `unsafe` to be called. `-> R` is left
  out for `void`. They are FFI-safe, are copied like integers, and are distinct from `fn(A) -> R`,
  the type of closures, which never cross the boundary.
- An `extern "C" fn` of the program is a value of type `extern "C" fn(..)` (or
  `unsafe extern "C" fn(..)` when declared `unsafe extern "C" fn`); where a closure type is
  expected, a safe one is a closure as before. A function of an `extern` block is a value of type
  `unsafe extern "C" fn(..)`. Lambdas, methods and generic functions are not C function pointers.
- `f(args)` calls a function pointer, also one held in a field (`callbacks.on_value(x)`). Calling
  an `unsafe extern "C" fn` needs `unsafe`. An `extern "C" fn` can be used where an
  `unsafe extern "C" fn` with the same signature is expected.
- A function pointer is never null. `Option<extern "C" fn(..)>` has the size of a pointer, with
  `None` as `NULL`, and is FFI-safe: nullable callbacks and results are written with it.
- `as` converts a function pointer to `usize` or to a raw pointer. Inside `unsafe`, it converts
  between function pointer types, and from a raw pointer or a `usize` to a function pointer; a
  null address panics (`null C function pointer`). Function pointers are not compared with `==`
  nor interpolated; compare them as `usize`.
- C calls an `extern "C" fn` of the program, and the program calls through a C function pointer,
  with C's own types ([ADR-0105](../adr/0105-c-types-at-the-ffi-boundary.md)): the types of
  `std::ffi` are C's (`c_char` is `char`, `c_long` is `long`), and a `@repr(C)` struct, union or
  opaque type is the C type of its name. So a callback that takes `const char *` or a pointer to
  a struct of a C library is compatible C, which `--sanitize` checks. When two `@repr(C)` types of
  a program have the same name, the first in the order of its modules is the C type of that name,
  and a callback taking the others may still be reported. Integers written as `i32` or `u8` are
  C's `int32_t` and `uint8_t`.
- C may call an `extern "C" fn` of the program through a pointer. A panic inside it ends the
  process with exit code 101; it never unwinds into C.
- `@any_thread` before an `extern "C" fn` says C may call it on a thread of its own, as audio
  libraries call theirs ([ADR-0122](../adr/0122-callbacks-protected-simd-and-packages.md), Q852
  and Q853). A program that uses one as a value counts references atomically, as programs using
  `std::thread` do. The other `extern "C" fn`s of a program with plain counts check that they run
  on the thread of `main`, and panic otherwise:

  ```sag
  @any_thread
  extern "C" fn stream(buffer: *mut f32, frames: i32) { ... }   // the audio thread

  extern "C" fn frame() { ... }                                   // sokol's main thread
  ```

  `@any_thread` elsewhere, or with arguments, is an error (`E0105`). A library without `main`
  checks nothing.

## `unsafe fn`

```sag
/// Halves `x`; the caller must pass an even number.
unsafe fn halve(x: i32) -> i32 { x / 2 }

const half = unsafe { halve(10) };
```

- `unsafe fn`, `pub unsafe fn`, `unsafe extern "C" fn` and `unsafe` methods may only be
  called inside `unsafe`. Their bodies are not unsafe by themselves: unsafe operations inside them
  need their own `unsafe` blocks, as in Rust 2024. A `///` comment should say what the caller must
  guarantee.
- An `unsafe fn` cannot be used as a closure; wrap the call in a lambda with an `unsafe` block.
- An override is `unsafe` exactly when the method it overrides is, and an `unsafe fn` cannot
  implement a method of an interface.
- `unsafe async fn` and `unsafe` blocks of C functions (`unsafe extern "C" { }`) are not
  supported.

## C globals

Rationale: [ADR-0086](../adr/0086-c-globals-and-std-io.md).

```sag
extern "C" {
  static c_name: *const c_char;
  static var c_counter: c_int;
}

const name = unsafe { string_from_c(c_name) };

unsafe { c_counter += 1; }
```

- An `extern "C"` block may declare C's global variables: `static NAME: T;` and
  `static var NAME: T;`, each `pub` or not and with its own `@cfg`. The name is the C symbol, and
  C defines the value: writing `= value` is an error (`E0100`).
- As in Rust, reading a C global or calling its methods happens only inside `unsafe` (`E0323`),
  since C may change it at any time, from any thread. A `static var` may also be assigned there,
  as a whole or by its fields; assigning, or changing a part of, a `static` is an error (`E0307`,
  `E0312`).
- Its type is FFI-safe (`E0322`).
- `&NAME` and `&mut NAME` are errors (`E0340`). `&raw const NAME` gives the address of any C
  global, and `&raw mut NAME` that of a `static var`; taking an address is safe.

## C symbols

A symbol (the name or `@link_name` of an imported function or C global, or an exported function)
must be an ASCII C identifier; a `@link_name` may also hold `$` after its first character. It cannot be a C keyword, `main`, a name reserved by C (starting with `__` or with
`_` and an uppercase letter), a name starting with `sag_` (the runtime's) or ending in `_t`,
and each symbol is defined once.

## FFI-safe types

Integers, floats, `bool`, raw pointers, references to FFI-safe types (non-null pointers for C),
C function pointers (also in an `Option`), `@repr(C)` structs and unions, and enums with an
integer representation. Fields of `@repr(C)` structs and
unions may also be fixed arrays of these (`[c_char; 256]`), laid out as C's `T name[N]`, and
arrays of such arrays at any depth (`[[f32; 4]; 4]`), laid out as C's `T name[A][B]`
([ADR-0119](../adr/0119-linking-for-apple-and-raw-arguments.md)); an array
is never a parameter or a result, since C passes a pointer to its first element instead. C has no
arrays of length 0, so they are errors in fields of `@repr(C)` structs and unions (`E0322`), except
as the field of an [opaque type](#opaque-types). `String`, `char`, enums, arrays,
tuples and other structs cannot cross the boundary: strings travel as `CString` pointers, and
characters as `u32`.

## Raw pointers

| Operation | Meaning | Needs `unsafe` |
|---|---|---|
| `*const T`, `*mut T` | Pointer types | |
| `*p` | The value `p` points to (a null pointer panics) | yes |
| `*p = value` | Writes through a `*mut T` | yes |
| `p.add(n)` | The pointer `n` elements further | yes |
| `p.is_null()` | Whether it is the null pointer | |
| `p == q`, `p != q` | Address comparison | |
| `p as *mut U`, `p as usize`, `n as *const T` | Conversions; `0 as *const T` is the null pointer | |
| `text.as_ptr()` | `*const u8` to the bytes of a `String` (not NUL-terminated) | |
| `array.as_ptr()`, `array.as_mut_ptr()` | Pointer to the first element; `as_mut_ptr` needs a `var` place | |
| `list.as_ptr()`, `list.as_mut_ptr()` | Pointer to the first element of a list, valid until its length changes | |
| `&raw const place`, `&raw mut place` | The address of a place, as `*const T` or `*mut T` | |
| `reference as *const T` | A reference parameter as a raw pointer (`&mut T` also as `*mut T`) | |
| `mem::into_raw(object)` | A class instance as a `*mut c_void` holding one reference | |
| `mem::from_raw<T>(p)`, `mem::borrow_raw<T>(p)` | The instance back, taking the pointer's reference or a new one | yes |

- A `*mut T` can be used where a `*const T` is expected.
- A pointer cannot point to a type holding `String`s or other ARC references.
- `&raw const` and `&raw mut` ([ADR-0078](../adr/0078-ffi-without-c-shims.md), increment 3), as
  in Rust, take the address of a place: a binding, a field (also of a class instance or a union),
  an element of an array, or `*pointer`. `&raw mut` needs a place that can be modified, and counts
  as modifying its binding. An element of a list is not a place for them, since the elements move
  when the list grows: use `list.as_mut_ptr()`. Taking an address is safe; using it needs `unsafe`.
- C fills buffers of lists: `count` with `&raw mut count`, then `list.resize(count, value)` and
  `list.as_mut_ptr()`. `fs::read` gives the bytes of a file, such as SPIR-V code, as a `List<u8>`, and
  `fs::write_bytes` writes a slice of them.
- [References](03-memory.md#references) meet C as pointers, as in Rust
  ([ADR-0079](../adr/0079-references-and-borrowing.md), Q496): a `&T` can be passed where a
  `*const T` is expected and a `&mut T` where a `*mut T` is (`frexp(x, &mut exponent)`), and
  `v as *const T` converts a reference parameter. In an `extern "C" fn`, an `extern` block or a C
  function pointer type, a reference parameter is a pointer C must never pass as null:
  `extern "C" fn compare(a: &i32, b: &i32) -> c_int` can be given to `qsort`.

## `unsafe`

- `unsafe { ... }` is a block expression; inside it the program may call C functions,
  dereference raw pointers, offset them with `add` and read C strings.
- Calling an `unsafe fn` or an `unsafe extern "C" fn` pointer, the conversions of function
  pointers above, and using a [`static var`](03-memory.md#global-state-g1), are unsafe
  operations too. A `static var` is how a callback that C calls without a context keeps state,
  and `&raw mut NAME` passes one to C.
- An `unsafe` block without any of these operations is a warning.
- Manual retain/release of class references is only possible inside `unsafe` (F2).

## `std::ffi`

The sizes of these types, and of `isize` and `usize`, are those of the target the program is
compiled for ([targets](../nova.md#targets)), not of the machine running the compiler.

The first module of the [standard library](11-standard-library.md), provided by the compiler:

| Name | Meaning |
|---|---|
| `c_char`, `c_schar`, `c_uchar` | C `char` (`i8`, or `u8` where C's `char` is unsigned: Linux and Android on ARM), `signed char`, `unsigned char` |
| `c_short`, `c_ushort`, `c_int`, `c_uint` | `i16`, `u16`, `i32`, `u32` |
| `c_long`, `c_ulong` | 32 bits on Windows and on 32-bit targets, 64 bits elsewhere |
| `c_longlong`, `c_ulonglong`, `c_float`, `c_double` | `i64`, `u64`, `f32`, `f64` |
| `c_void` | C's `void`, only behind a pointer |
| `CString` | A NUL-terminated copy of a string (ARC) |
| `string_from_c(p: *const c_char) -> String` | Copies a C string; invalid UTF-8 becomes U+FFFD. Needs `unsafe`; a null pointer panics |

- The C types are aliases of Sagitario's own types for the target, as in Rust.
- `Library` loads dynamic libraries ([below](#dynamic-libraries)).
- `CString::new(text) -> Result<CString, String>` fails with
  `nul byte found in provided data at position: N` when the text contains a NUL byte.
  `c.as_ptr()` is a `*const c_char` valid while `c` is alive.

## Dynamic libraries

Rationale: [ADR-0078](../adr/0078-ffi-without-c-shims.md) (increment 4).

```sag
use std::ffi::{c_int, Library};

const vulkan = Library::open("vulkan-1.dll")?;
const found = vulkan.symbol("vkGetInstanceProcAddr").unwrap();
const get_proc = unsafe { found as unsafe extern "C" fn(*mut c_void, *const c_char) -> Option<unsafe extern "C" fn()> };
```

| Function | Result |
|---|---|
| `Library::open(path) -> Result<Library, String>` | Loads a library by its path, or by its name as the system finds it (`LoadLibraryW`, `dlopen`); the error names the path and the system's reason |
| `library.symbol(name) -> Option<unsafe extern "C" fn()>` | The function `name`, or `None`; converted to its own type with `as` inside `unsafe` |

- A library is never unloaded: the function pointers taken from it stay valid until the program
  ends. Linking a program with `[link]` remains the way for libraries it always needs.
- `Library` is written in Sagitario (`compiler/std/ffi.sag`) on functions of the runtime.

### Plugins

Rationale: [ADR-0123](../adr/0123-plugins.md), Q861. A plugin is a Sagitario library that a
Sagitario program loads with `Library` and shares its values with, as a game an engine reloads
while it runs:

```sag
const game = Library::open("target/debug/libgame.dylib")?;

unsafe {
  const start = game.symbol("sag_plugin_start").unwrap() as unsafe extern "C" fn();
  const create = game.symbol("game_create").unwrap() as unsafe extern "C" fn() -> *mut c_void;

  start();                                           // its decorators
  const component: Component = mem::from_raw(create());
}
```

- The plugin is built with `[lib] outputs = ["plugin"]` in its `Nova.toml` (`sag build --plugin`),
  and the program with `plugin-host = true` in `[package]` (`--plugin-host`). The plugin has no
  runtime of its own: its strings, lists and instances are the program's, and it uses the
  program's statics of the standard library and of its dependencies, which must be the
  program's dependencies too. Its own package keeps its statics.
- The instances a plugin creates are of the program's classes for `is`, `as` and calls of their
  methods, and `TypeId`s agree; `reflect::fields` carries their state to the instances of a new
  version of the plugin.
- A plugin and its program count references atomically. A plugin exports `sag_plugin_start`,
  which runs its decorators; the program calls it after loading it.
- A plugin is never unloaded: to reload one, the program loads the new version from another
  path, so the values created by the old one stay valid.
- Plugins are not supported on Windows yet.

## Opaque types

Rationale: [ADR-0103](../adr/0103-build-scripts-and-binding-generation.md) (Q721).

```sag
@repr(C)
struct SDL_Window {
  prv _unused: [u8; 0];
}

extern "C" {
  fn SDL_CreateWindow(title: *const c_char, width: c_int, height: c_int, flags: u64) -> *mut SDL_Window;
  fn SDL_DestroyWindow(window: *mut SDL_Window);
}
```

- A `@repr(C)` struct whose only field is a `prv` array of length 0 is an opaque C type, as
  bindgen writes C's `typedef struct SDL_Window SDL_Window;`: C defines its contents and its size.
  Each one is a type of its own, so a `*mut SDL_Window` is no `*mut SDL_Renderer`.
- Its values never exist: it is only used behind a raw pointer. A binding, parameter, result,
  field or type argument of its type, a literal of it, `mem::size_of` and `mem::align_of` of it are
  errors (`E0322`), and so are its methods. `*p` and `p.add(n)` of a pointer to it are errors
  (`E0310`). Generic code given it as a type argument that holds a value of it, as `ptr::read`,
  is an error of the call that needs that code (`E0322`), found when the program is compiled.
- Its C is an incomplete struct, declared and never defined.

## C-compatible structs

`@repr(C)` gives a struct the C layout (fields in declaration order with C's alignment). Its
fields must be FFI-safe:

```sag
@repr(C)
struct Timespec {
  pub tv_sec: i64;
  pub tv_nsec: i64;
}
```

- Class instances do not cross the FFI boundary directly. `mem::into_raw` gives a
  `*mut c_void` that holds one reference of an instance, which C keeps as context
  (`void *user_data`); `mem::borrow_raw<T>` gives the instance from it, and `mem::from_raw<T>`
  takes the reference back ([`std::mem`](11-standard-library.md#stdmem), [ADR-0120](../adr/0120-engine-language-features.md), Q841).

### Packed and aligned structs

Rationale: [ADR-0120](../adr/0120-engine-language-features.md), Q842.

```sag
@repr(C, align(16))
struct VsParams {            // a uniform block of a shader
  pub mvp: [[f32; 4]; 4];
}

@repr(C, packed)
struct Header {              // C's #pragma pack(1)
  pub tag: u8;
  pub size: u32;             // at offset 1
}
```

- `@repr(C, packed)` places the fields of a struct or a union without padding, as C's
  `#pragma pack(1)`. Its alignment is 1.
- `@repr(C, align(N))`, where `N` is a power of two from 1 to 8192, aligns the struct or the union
  to at least `N` bytes, and makes its size a multiple of that alignment. It never lowers the
  alignment C gives it.
- A struct cannot be both packed and aligned (`E0105`).
- A field of a packed struct may be misaligned, so `&` and `&mut` do not lend it, nor an element
  of it (`E0340`). Reading and writing it, and `&raw const` and `&raw mut` for C, are allowed.

## Unions

Rationale: [ADR-0078](../adr/0078-ffi-without-c-shims.md) (increment 2).

```sag
@repr(C)
union ClearValue {
  pub color: [f32; 4];
  pub depth_stencil: DepthStencil;
}

var value = ClearValue { color: [0.0, 0.0, 0.0, 1.0] };
value.depth_stencil = DepthStencil { depth: 1.0, stencil: 0 };
const depth = unsafe { value.depth_stencil };
```

- A union's fields share their memory, as in C. It needs `@repr(C)`, and its fields are FFI-safe
  (so they hold no reference-counted values).
- A literal sets exactly one field. Writing a field with `=` is safe; reading a field (also to
  change part of it, or with `+=`) needs `unsafe`, since the union may hold another one.
- A union is a value type like a struct: copied when assigned, changed through `var` bindings.
  Generic unions, unions implementing interfaces and functions of unions are not supported.

## Enums with an integer representation

```sag
@repr(i32)
enum Result {
  Success = 0,
  NotReady,
  OutOfMemory = -1,
}

const code = Result::NotReady as i32;
const back: Option<Result> = Result::from_raw(code);
```

- `@repr(i8)` to `@repr(u64)`, `@repr(isize)` and `@repr(usize)` give an enum without data that
  integer type, and `@repr(C)` gives it `i32`, C's `int`. Its values are laid out as that integer
  and are FFI-safe.
- A variant may take its value with `= N` or `= -N`; the first one is `0` otherwise, and each
  other one the previous plus one. A value must fit in the type and be unique. Explicit values
  need a representation, and an enum with one cannot be generic nor have variants with data.
- `as` converts a value to any integer type. `Name::from_raw(n) -> Option<Name>` converts an
  integer of the representation, giving `None` for a value that is no variant.
- A value C stores that is no variant (read through a pointer or from a C structure) is not
  undefined behavior: matching or comparing it panics with
  `invalid value 9 for enum Name`. C enumerations whose values combine as flags are written as
  integer constants instead.

## Not yet

Bindings are generated from C headers by the library `bindgen` of build scripts
([Nova](../nova.md#bindings-from-c-headers),
[ADR-0103](../adr/0103-build-scripts-and-binding-generation.md)). Defining variadic functions,
bitfields and packed structs are not supported. C++ libraries are used through their C
interfaces.
