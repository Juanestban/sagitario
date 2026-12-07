# Compiler architecture

How the `sag` compiler is structured. It is written in Sagitario (`compiler/`) and builds from a
seed of the C it generates for itself ([ADR-0067](adr/0067-bootstrap-from-the-seed.md)).
Rationale: [ADR-0001](adr/0001-compile-to-c-via-sir.md),
[ADR-0015](adr/0015-compiler-architecture-and-toolchain.md).

## Pipeline

```
.sag files ─▶ lexer ─▶ parser ─▶ AST ─▶ resolve ─▶ types ─▶ SIR ─▶ codegen_c ─▶ .c ─▶ clang/gcc ─▶ executable
                                                                       ▲
                                         runtime/sagitario_runtime.h ─┘ included; the runtime is std::core
```

Phases communicate only through data structures (tokens, AST, typed AST, SIR). There is no
global mutable state; `sag check --dump=tokens|ast|resolve|declarations|types|c` prints the
result of each pass, which the expected dumps of `tests/` check (docs/testing.md).

A program is a *package* of modules, declared with `mod` as in Rust (docs/spec/09-modules.md,
ADR-0111). The loader lexes and parses the entry file, then the file of each `mod name;` it
declares (`name.sag` or `name/mod.sag`, in the directory `Module::dir` gives), and adds each
inline `mod name { ... }` as a module of its own; the modules of `std` a program names are loaded
through `resolve::modules::module_references`. Resolution builds the module tree, resolves `use`
declarations (again while re-exports find new names) and checks visibility; from then on the
package is analyzed as a whole, and functions and types are numbered across all modules.

## Repository layout

```
compiler/           the compiler and Nova, written in Sagitario (compiler/Nova.toml)
  src/main.sag            `sag`: the command line
  src/version.sag         the version of Sagitario, shared by `sag`, its language server and Nova
  src/span.sag            source files, file ids, byte offsets, spans, line/column mapping
  src/diagnostics/        diagnostics (code E0001…, severity, spans, notes), rendering, and the
                          registry of codes (codes.sag)
  src/lexer.sag           hand-written lexer: text → tokens (unicode.sag: the Unicode data it uses)
  src/ast/                AST definitions and their dump
  src/parser.sag          recursive descent + Pratt parsing for expressions: tokens → AST
  src/cfg.sag             the conditions of `@cfg`, which the parser checks and evaluates
  src/loader.sag          reads the entry file and the modules, dependencies and std it reaches
  src/resolve/            module tree, `use`, name resolution, visibility
  src/types/              type checking, local inference, generics, inheritance, interfaces,
                          flow analysis, `Send` and the check of `thread::spawn` (send.sag), and
                          references with the borrow checker (borrow.sag)
  src/sir/                SIR definition + lowering from the typed AST + retain/release insertion
  src/codegen_c.sag       SIR → C11 text
  src/driver/             orchestrates the pipeline, embeds the runtime's header, invokes the C compiler;
                          library headers (header.sag) and targets (targets.sag)
  src/fmt/                `sag fmt`, `nova fmt` and LSP formatting: the formatter, on tokens and
                          the whitespace and comments between them, and `sagitariofmt.toml`
                          (docs/fmt.md)
  src/lsp/                `sag lsp`, the language server
  src/nova_main.sag       `nova`: the package manager (docs/nova.md), with src/nova/
  std/                    the prelude and the standard library written in Sagitario; unicode.sag
                          holds the tables of `char` that tools/unicode.rs generates
runtime/            the header the generated C includes: C types and inline functions (the runtime is std/core.sag)
bootstrap/          the seed of each host (the C of the compiler, in seed/<host>/, with the header) and the scripts that build
                    the compiler from it with a C compiler alone (see testing.md)
tests/              end-to-end suites, and their harness in Sagitario in tests/harness/ (see testing.md)
install/            the installers of a release: install.sh (Linux, macOS) and install.ps1 (Windows)
editors/vscode/     the VS Code extension
```

The compiler is written in plain Sagitario, and its C is strict C11 like any program's. Each pass
reads the result of the previous ones; none depends on a later pass, except that the loader,
which runs the lexer and the parser, is shared by the driver and the language server.

The parser expands the built-in macros ([ADR-0103](adr/0103-build-scripts-and-binding-generation.md),
Q723-Q726) as it reads them, so no later pass sees them: `concat!`, `env!` and `include_str!`
become string literals, and `include_bytes!` an array literal of `u8`s, reading files relative
to the file being parsed (`Parser.location`). `include!(path);` is kept in `Module.includes`, and
the loader lexes and parses each file it names and adds its imports and items to the module,
with the spans of that file (`Loader::expand_includes`).

## SIR

Sagitario Intermediate Representation: a typed, lower-level form where

- generics are already monomorphized,
- ARC retain/release are explicit instructions,
- method calls are resolved to direct calls or vtable calls (devirtualized when no override
  exists),
- `?`, `match` and closures are lowered to explicit control flow and environments.

SIR is structured (`If`/`Loop`/`ForRange`/`ForArray` rather than a control-flow graph), since
it is emitted as C. Fields and array elements are *places*: a local plus field and
bounds-checked index projections. Enum values (including `Option` and `Result`) have a tag, the
index of their variant, and the fields of that variant, read only after testing the tag. A
`match` tests each arm's pattern without binding anything, then binds copies of the matched
parts, so a failed arm or guard leaves nothing unreleased.

ARC is explicit. A type is *managed* if it contains a `String` or another reference (a class
instance, a `StringBuilder`, a `CString`), directly or inside structs, enums and arrays. Every
managed binding owns one reference to each one inside it and is released at
the end of its block, before `break`/`continue`/`return`, or when overwritten (the new value is
retained first); temporaries are released at the end of the statement or branch that created
them; parameters are borrowed; return values are owned by the caller. Building a struct or
array retains its parts. Reading a managed field or element borrows it; reading an unmanaged
one copies it at that point. Arguments of a call to a method that modifies `self` (inferred by
the type checker, ADR-0028) that borrow a managed value are copied first, since the method may
modify the receiver they borrow from. Fields of class instances are places behind a
`ClassField` projection; since any call may change them through another reference, reading a
managed value from one takes an owned copy, and an instance reached through another place is
retained for the statement. `new C(args)` allocates the instance (`Alloc`) and calls the
initializer on it.

References ([ADR-0079](adr/0079-references-and-borrowing.md)) are C pointers. The type checker
gives a reference parameter used as the base of a field, an element or a method call the type
of the value it refers to (`borrow::deref_base`); SIR then reads that path as the place behind the
pointer (`Projection::Borrowed`, `(*lN)`), and passes it on as the pointer itself when its type
is still a reference. `&value` lowers to `Operand::Ref` of the place, or of a temporary; a class
instance a lent field is reached through gets an owned copy for the statement. `borrow.sag` holds
the operators, and the borrow checker, a pass over each function after the type checker (skipped
when it reported errors): where references may appear, and the exclusivity of `&mut` among the
arguments of a call. A slice is a `sag_slice` (data, length and the list it views, or NULL),
built by `Rvalue::Slice` and managed like a reference: making or retaining one retains the list
and adds to its `lent` count, releasing it undoes both, and the runtime functions that change a
list's length panic while `lent` is not zero. `Projection::SliceElem` reads an element through
`sag_slice_at`.

SIR is the place for ARC optimizations and the boundary behind which other backends (LLVM)
could be added. After lowering, `sir/arc.sag` deletes the retain and the release of a temporary
moved into a binding or a place, and a retain followed by a release of the same local
([ADR-0091](adr/0091-fewer-reference-counts.md)); `SAG_NO_ARC_PASS` turns it off.

An `async fn` (`sir/tasks.sag`, [ADR-0072](adr/0072-async-await-increments.md)) becomes two
functions. The one callers call creates the `Task` (a class of the prelude) and a frame, the
environment of a closure whose captures are the task and the parameters, and calls that closure
once. The closure is the body, marked with its frame (`Function::frame`): an `await` of a task
that has not finished adds the closure to that task's waiters and becomes an `Await` statement,
which records the state and returns, followed by `Resumed`, where the body continues; `return`
completes the task. Each `Await` lists the locals that own values there (the bindings of the open
blocks and the pending temporaries). For `async fn main`, the C `main` calls a third function that
runs the executor until the task of `main` finishes.

## C code generation

- Output is strict, portable **C11**: no GCC/clang extensions (no statement expressions, no
  bare `__attribute__`; any compiler-specific feature hides behind a runtime macro with a
  portable fallback).
- **No undefined behavior**: signed arithmetic goes through runtime helpers that detect
  overflow (panic in debug, wrap in release); shifts, division and indexing are checked.
- `#line` directives map C back to `.sag` sources (the file and line of each statement); one is
  repeated right before each runtime check that reports `__LINE__`, since a statement can span
  several C lines. Their paths use `/` on every system, so that the C does not depend on the
  machine that generates it.
- `sag build --emit-c` writes the generated C for inspection.
- The frame of an `async fn` is its environment `sag_envN`, with its state, every local of its
  body and the counters of its loops after the captures, so that they survive a suspension. The
  body starts with a `switch` on the state that jumps (`goto`) to the `Resumed` label of the
  `await` it stopped at; this is valid C11, since every value it needs lives in the frame. Before
  the body, `sag_frame_dropN` releases the locals an `Await` lists, for the frames still suspended
  when the program ends.
- Each struct becomes a C struct `sag_sN` (fields `fN`), each enum a `sag_eN`, and each array,
  `Option` and `Result` type a `sag_tN`. Arrays wrap a C array; enum-like types hold a `tag` and
  a union `u` with a struct `vN` per variant with fields. All are copied by assignment and
  passed by value, and emitted in dependency order. Managed ones get
  `sag_retain_*`/`sag_release_*` functions. A method that modifies a struct's or enum's `self`
  receives a pointer to the caller's value.
- Each class becomes a C struct `sag_cN` whose first member is its parent's struct (`base`) or,
  without parent, the runtime's `sag_object` header (strong and weak counts, drop function,
  vtable), followed by its own fields. Every class value is a `sag_object *`, so an instance
  passes for any ancestor without conversions; a field is read through the struct of the class
  that declares it. `sag_new_cN` allocates a zeroed instance with one reference, and
  `sag_drop_cN` releases its own fields and then its parent's when `sag_object_release` drops the
  last reference. Destruction is iterative: objects released while another is being destroyed
  wait on an explicit stack.
- Methods that are abstract or overridden somewhere (decided by the type checker) get a slot in
  the vtables `sag_vtable_cN`; calls to them convert the entry back to the method's own function
  type. Other methods and `zod` calls are direct. Every initializer sets the instance's vtable to
  its class's after `zod.new(...)` (SIR `SetVtable`), and an abstract method's body panics.
- A `weak` field is a bare `sag_object *` (NULL for `None`) holding a weak reference. SIR reads it
  with `WeakLoad` (`sag_object_upgrade`: a strong reference while the instance is alive) and
  writes it with `WeakStore` (`sag_object_weak_set`). An object's memory is freed when both its
  strong and weak counts reach zero.
- An interface value is a `sag_dyn`: an object (an instance, or a box `sag_bN` holding a copy of
  a struct or enum) and an itable `sag_it_K` for the interface and the object's type. SIR builds
  the itables while lowering (`ToDyn` converts a value, `DynUpcast` moves to an ancestor
  interface, `Callee::Dyn` calls an entry). An itable lists thunks calling the type's methods
  (through the vtable when they vary), the interface's default methods, a getter and a setter per
  field, and the itables of the parent interfaces.
- An arithmetic operator on a type other than a number or a string (`types/operators.sag`) is
  recorded like a method call of its interface's method (`TypedModule::method_calls` and
  `call_args` on the expression, or on the target of `+=`), which SIR lowers with the method calls
  (`method_call_with`, with the receiver's value when `+=` evaluated its place); on numbers and
  strings reached through a bound, `collections::primitive_operator` emits the operator itself.
- An `impl Interface for Type` block (`Item::Impl`) registers its methods with the type as their
  owner (`FnInfo::block`, `Resolution::blocks`) but outside the type's own functions, and the
  interface joins the type's `ImplEntry` with the block that implements it. The method of an
  instantiation of an interface is found by `TypedModule::block_method`, which `method_for` (the
  itables and calls on known types) tries before the type's methods by name.
- Generics are monomorphized while lowering: generic functions, methods of generic types and
  interface methods are templates, instantiated on demand from a worklist with the type
  arguments the checker recorded (`TypedModule::call_args`), and every type of an instance is
  substituted. Each class type with its arguments is a class instance (`sag_cN`) with its own
  struct, constructor, destructor and vtable; generic structs and enums become one `sag_tN` per
  instantiation. Interface methods called on a known type go straight to its method or to the
  default instantiated for it.
- A function value is a `sag_fnval`: a function pointer and an environment, an ARC object
  `sag_envN` holding copies of the captures, or NULL when nothing is captured. The resolver
  records each lambda's own bindings and captures (`Resolution::lambdas`). SIR lowers each lambda
  into a function of its own while lowering the enclosing one, with a remapped local numbering:
  local 0 is the environment, then the parameters, the captures (copied out of the environment
  with `EnvField` projections) and its bindings. `Rvalue::Closure` allocates the environment, and
  `Callee::Closure` calls a value, casting the pointer to the exact signature and passing the
  environment first. Named functions used as values (`Rvalue::FnValue`) are called through
  wrappers `sag_wrap_N` that ignore the environment.
- A `static` ([ADR-0083](adr/0083-global-state.md)) carries a function without parameters that
  computes its value (`StaticDecl::init`), registered in `Resolution::functions` without a name,
  so the resolver, the type checker and SIR treat it as any function; `Resolution::statics` and
  `TypedModule::static_type` give its type. Its place is its storage, reached through the address
  `sag_static_N(file, line)` returns (`Callee::Runtime`, then `Projection::Borrowed`), which
  `Generator::statics` writes with the storage and state of the static: it computes the value on
  the first use (`sag_static_begin` and `sag_static_end` in the runtime, which make other threads
  wait). A static the compiler computes from constants (`TypedModule::static_values`) starts its
  storage with the value. The runtime releases the values at exit for the leak check. A
  `@thread_local` one (`StaticDef::thread_local`) has `_Thread_local` storage and stage, computed
  without locks (`sag_static_local_begin`, `sag_static_local_end`); each thread releases its
  values when it ends (`sag_thread_run`), and the main thread at exit.
- A program can span several packages (`Package::packages`): the one being compiled, then its
  dependencies, each with its own module tree (`Module::package`, `Resolution::package_roots`).
  The driver loads each dependency's root module and the modules it declares. `pkg` names
  the root of the current module's package, and a dependency's name is a further path root.
  Everything is then checked and lowered as one program. Nova, not the compiler, reads the
  manifests and checks the graph (names, libraries, no cycles).
- The prelude part written in Sagitario (`compiler/std/prelude.sag`, followed by
  one range function per integer type that the driver generates) is embedded by the driver as a
  module outside the package tree; the resolver looks names up there after a module's own items
  and imports. The compiler finds the items it relies on by name (`Resolution::prelude_item`,
  `TypedModule::prelude`): `Iter`, `Map`, `Entry`, `Ordering`, `Eq`, `Ord`, `Hash`, and the
  private functions behind methods such as `List::sort` or `String::split`
  (`BuiltinMethod::Prelude`, called with the receiver first). Prelude functions are templates,
  lowered only when used.
- The standard library modules written in Sagitario (`compiler/std/*.sag`)
  are embedded by the driver too. It loads one when a loaded module names it
  (`resolve::modules::std_references`) and lists them in `Package::std`; the resolver makes
  them children of a `std` module outside the package tree (`Resolution::std_root`), next to
  `std::ffi`, which the compiler implements. `std` has its own file (`compiler/std/mod.sag`,
  loaded with the first module of `std`) for helpers that only its modules see. Their functions
  are templates like the prelude's (`Resolution::in_library`). Their `extern` blocks declare runtime functions
  (`Resolution::is_runtime_extern`: names starting with `sag_`, which may take and return
  `String`); the C backend calls those directly, without an FFI wrapper. `std::process::exit`
  is `Builtin::Exit`, typed `Never` like `panic`.
- The standard library calls the system through `std::sys` (S1,
  [ADR-0085](adr/0085-conditional-compilation-and-std-time.md)): the C library and POSIX on
  Unix, and the UTF-16 functions of kernel32 on Windows, declared in `extern "C"` blocks chosen
  with `@cfg`; Windows error codes become `errno` values, so that error kinds and messages match
  on every system. `Command` runs programs with `fork` and `execve` on Linux and Android, with
  `posix_spawn` on Apple systems, and with `CreateProcessW` and overlapped pipes on Windows. The
  atomics of `std::sync` are fields of the compiler's `std::sys::Atomic`, and its locks are the
  system's ([ADR-0087](adr/0087-atomic-storage-and-std-sync.md)). The runtime's core keeps what
  each thread does when it starts and ends (`sag_thread_prepare`, `sag_thread_run`,
  `sag_thread_finish`) and its own threads for `task::spawn_blocking`, until S3.
- A `List<T>` is a `sag_object *` to a `sag_list`: the elements in a buffer with one spare slot,
  and a function releasing one element (`sag_elem_release_N`) when they are managed. An element
  is a place behind the list (`Projection::ListElem`, bounds-checked by `sag_list_at`); like a
  field of a class instance, reading a managed one takes an owned copy. Pushing and inserting
  store an element the SIR has retained; popping and removing move one out. `for` over a list
  reads its length at every step; over an `Iter` it calls `next` until `None`, moving each value
  into the loop variable, which is released at the end of each iteration. `(a..b).rev()` and
  `(a..b).step_by(n)` in a `for` become a `ForRange` over an unsigned offset, so no value past
  the type's limits is computed.
- `equals`, `compare` and `hash` on integers, `bool`, `char` and `String` (directly or through
  a bound in generic code) are lowered to comparisons and to `sag_hash_u64`/`sag_string_hash`.
- Indexing goes through `sag_index_at`, which panics when the index is out of bounds.
- When `main` returns `Result<(), String>`, the C `main` prints an `Err` and exits with code 1.
- Every aggregate is declared (`typedef struct sag_sN sag_sN;`) before any is defined, so raw
  pointers can refer to any type, including the struct that contains them.
- FFI (docs/spec/10-ffi.md): calls to C functions and exported `extern "C" fn`s go through a
  second translation unit, `sag_ffi.c`, which includes no system header (only `stdint.h`,
  `stddef.h`, `stdbool.h`). It declares each C function with the program's signature and
  defines a wrapper `sag_ffi_N` for it, plus a function with each exported symbol that calls
  the Sagitario function; exported functions are the only non-`static` ones. A dereference
  goes through `SAG_CHECK_PTR`, which panics on a null pointer.
- A variadic C function ([ADR-0103](adr/0103-build-scripts-and-binding-generation.md), Q720) is
  declared in `sag_ffi.c` with `...` after its parameters. A wrapper cannot forward extra
  arguments, so each call with other types of extra arguments gets a wrapper of its own: lowering
  registers it in `Registry.variadic_calls`, an `ExternDecl` with `fixed` set whose parameters
  are those types, and the call's `Callee::Extern` is its index after the externs of the blocks.
- C's own types at the boundary ([ADR-0105](adr/0105-c-types-at-the-ffi-boundary.md)): the FFI
  unit writes the types of `std::ffi` as C's (`Type.c_name`, kept from the name the program
  wrote) and each `@repr(C)` type with a tag of its name (`Generator.c_tags`, the first type of a
  name taking it; `StructLayout.repr_c`), with members of C's types and the fields' names. Its
  wrappers take the program's types and call C with C's, converting pointers with casts and
  structs passed by value through a union of both. An `extern "C" fn` used as a value is the
  trampoline `sag_cb_N` of the FFI unit, which calls the function (no longer `static`); a C
  function of an `extern` block used as a value is the function itself
  (`sag_ffi_N_pointer()`); and a call through a C function pointer goes to `sag_call_N` of the
  FFI unit, which calls through C's type (`sag_cpN`). The program's unit keeps its own names,
  since its header includes the tags of the system's headers.
- An opaque C type (Q721) is only declared, `typedef struct sag_sN sag_sN;`, and never defined
  (`StructLayout.opaque`). The checker rejects its values; generic code given one as a type
  argument is checked when its instance is lowered, since a local of that type would be a C
  value of an incomplete type (`Layouts::holds_opaque`).
- C function pointer types (`extern "C" fn(..)`, [ADR-0078](adr/0078-ffi-without-c-shims.md))
  become one `typedef R (*sag_pN)(A, B);` per signature, shared by safe and unsafe ones and
  emitted in both translation units after the declarations of the aggregates. An `extern "C" fn`
  of the program is the pointer to its function (`Rvalue::CFnValue`), a C function of an `extern`
  block the pointer to its wrapper `sag_ffi_N` (`Rvalue::ExternFnValue`), and `Callee::Pointer`
  calls one. `Option` of a function pointer is the pointer itself: `sir::project` turns its tag
  into `Projection::NonNull` and its field into the place itself, and `None` is `NULL`. Converting
  a function pointer to or from an address goes through a union in `sag_pN_address` and
  `sag_pN_from` (which panics on `NULL`), since ISO C11 does not define casts between function and
  data pointers. A program using one of its `extern "C" fn`s as a value is compiled with
  `SAG_THREADS`, since C may call it on another thread.
- A union is a struct whose layout says so (`StructLayout::is_union`): a C `union`, built by
  `Rvalue::UnionValue` with a designated initializer. An enum with an integer representation
  (`EnumLayout::repr`) is that integer: its variants are their values, `matching::tag` reads the
  position of the variant through `sag_eN_index` (which panics on any other value), and
  `Name::from_raw` checks a value with `sag_eN_valid`. `mem::size_of` and `mem::align_of` are
  `sizeof` and `_Alignof`, and `mem::zeroed` a helper writing every byte of its type.
  `&raw const` and `&raw mut` are `Operand::Ref` of their place.
- Planned (F2): `Option<ClassRef>` as a nullable pointer.

## Runtime

The core of the runtime is `std::core` (`compiler/std/core.sag`), in Sagitario, which every program
compiles, exporting the C symbols the generated code calls
([ADR-0110](adr/0110-the-core-in-sagitario.md)). What stays C is `runtime/sagitario_runtime.h`,
embedded in the `sag` binary (`include_str!` in `compiler/src/driver/mod.sag`) and included by the
generated code: the C types of values and inline functions, such as checked arithmetic and counts
([ADR-0129](adr/0129-the-core-complete.md)). Together they provide:

- ARC object header and retain/release, through `sag_count`, a union atomic or plain by object:
  in a program using threads (`SAG_THREADS`), `Send` objects and those of `std::thread`,
  `std::sync`, `std::task` and `std::sys` count atomically, the rest plainly, as Rust's `Arc` and
  `Rc`; the header's `sag_object` keeps the kind (`shared`), and strings and `CString` are always
  atomic there ([ADR-0128](adr/0128-counts-by-object.md)),
- threads for `std::thread`, which `std::sys` starts and joins (pthreads or Windows'
  `CreateThread`) and the core runs (`sag_thread_prepare`, `sag_thread_run`); the stack of objects being destroyed is per thread, and the first thread to
  panic ends the program,
- locks (with a condition variable, for channels) and atomic cells for `std::sync`
  (`sag_sync_*`, [ADR-0046](adr/0046-mutex-and-atomics.md)): runtime objects returned as the
  environment of a `fn()` value, so ARC frees them; the number of processors for
  `thread::available_parallelism`,
- panic (message, file, line, exit code 101), including the array bounds check
  `sag_index_at`,
- `String` storage and UTF-8 helpers, allocation,
- the printing of the prelude (`print`, `println`), through C's streams as `std::io`,
- overflow-checked integer helpers (`sag_add_i32_at`, ...) that panic in debug and wrap when
  compiled with `-DSAG_RELEASE` (`sag build --release`), saturating float-to-integer casts,
- a string builder used by template strings, with shortest round-trip float formatting,
- the `String` API (`sag_string_*`; `trim` and `substring` return views sharing the buffer),
  parsing (`sag_parse_*`), ASCII `char` helpers and the ARC `StringBuilder` (`sag_builder_*`),
- FFI support: the ARC `CString` (`sag_cstring_*`), `sag_string_from_c_at` (lossy UTF-8),
  `sag_c_char` (C's `char`), the raw pointer macros (`SAG_PTR_ADD`, `SAG_CHECK_PTR`,
  `SAG_LIST_PTR`, ...); the dynamic libraries of `std::ffi::Library` are written in `std::sys`
  (`dlopen`, linked with `-ldl` on Linux and Android, or `LoadLibraryW`),
- a live-object counter checked at exit when `SAG_LEAK_CHECK` is set (exit code 102),
- the executor of tasks of each thread (`sag_task_*`, [ADR-0072](adr/0072-async-await-increments.md)):
  the functions ready to resume tasks, first in first out, the timers of `task::sleep`, by
  deadline, and the frames suspended, which `sag_rt_finish` (and the end of a thread) releases
  without running them; and, with threads, the inbox where the jobs of `task::spawn_blocking` arrive
  when their thread ends, guarded by a lock and a condition variable on which the executor waits,
  until its next timer at most ([ADR-0073](adr/0073-spawn-blocking.md)).

Anything expressible in Sagitario belongs in `compiler/std/` instead.

## C toolchain

- Official compiler: **clang** on Windows (UCRT + MSVC linker), Linux and macOS; **gcc** is
  also tested on Linux.
- Detection order: `SAG_CC` environment variable or `--cc` flag, then `clang` on `PATH`, then
  `gcc`. If none is found, `sag` fails with installation instructions per OS.
- `--sanitize` (always used by the test harness) adds `-fsanitize=address,undefined
  -fno-sanitize-recover=undefined` where the toolchain supports it (not MinGW). A toolchain that
  compiles the C only without them is reported as missing its sanitizer libraries.
- Windows ([ADR-0018](adr/0018-windows-c-toolchain.md)): the supported compiler is official
  LLVM clang targeting `x86_64-pc-windows-msvc`. MinGW clang (`*-windows-gnu`, detected with
  `-dumpmachine`) is tolerated with a warning and without sanitizers. When running sanitized
  programs, the driver adds the sanitizer runtime directory to the child `PATH`.
- MSVC `cl` ([ADR-0044](adr/0044-c-toolchains.md)) is tolerated too, without sanitizers. It is
  recognized by its file name (`CCompiler::cl`), needs a Developer Command Prompt (`INCLUDE`),
  and has its own options in `Toolchain` (`/std:c11`, `/Fo`, `/Fe`, `/link`, `/LD`), with
  `lib.exe` for static libraries. `zig cc` is not supported.
- Builds go through objects: the generated C (strict C11, `-pedantic-errors`) and the
  package's C sources (C11) are compiled separately, then linked into an executable, archived
  into a static library or linked into a dynamic one (`-fPIC` outside Windows). A failure in the
  generated C alone is an internal compiler error; one in the package's sources or libraries is
  an error of the package. A dynamic library exports only the `extern "C" fn` functions,
  through a module-definition file (Windows), a version script (Linux) or an exported symbols
  list (macOS). `driver/header.sag` writes a library's C header from the typed program, spelling
  `c_char` as `char` from the type written in the source.
- Executables reserve an 8 MiB stack on Windows (`/STACK` through the linker), the default of
  Linux and macOS, so programs recurse as deeply on every system
  ([ADR-0055](adr/0055-driver-and-cli-port.md)).
- Threads: the generated C of a program using `std::thread` or `std::sync` (`GeneratedC::threads`)
  starts with `#define SAG_THREADS 1`; they compile with `-pthread` outside Windows and
  with `/experimental:c11atomics` under `cl`. `--sanitize=thread` uses `-fsanitize=thread` where
  the target has it (not Windows), and otherwise the usual sanitizers.
- Cross-compilation (`driver/targets.sag`): a target gives the C compiler with the arguments every call
  needs (`CCompiler::args`: `--target=<triple>`, and `-isysroot` for iOS) and the facts the type
  checker needs (`TargetInfo` in `Package::target`: pointer width, size of C's `long`, sign of
  C's `char`, and the system and processor of `@cfg`). Without `--target` they are those of the
  machine running the compiler (`TargetInfo::host`).
- Conditional compilation ([ADR-0085](adr/0085-conditional-compilation-and-std-time.md)): the
  loader gives the parser the target (`Loader::target`), and the parser leaves out each item, `use`
  or function of an `extern` block whose `@cfg` does not hold (`Parser::cfg_holds`, `cfg::holds`),
  after parsing it, so that the resolver never sees it.
- The standard library on the system (S1, [ADR-0084](adr/0084-a-complete-language-and-the-engine-apart.md)):
  `compiler/std/sys.sag` (`std::sys`, which only `std` can name) declares the C API of each system
  with `@cfg`, and the modules of `std` call it instead of functions of the runtime. A function
  that the runtime's core still calls keeps its C name with `@export`. Its module is in
  `loader::CORE_STD`, which every program loads, and `mono::require` makes its instance. The C
  declarations of the standard library are compiled in `sag_std_ffi.c`, apart from the program's
  `sag_ffi.c`, so that both may declare the same C function with other types.

## Language server

`sag lsp` (`compiler/src/lsp/mod.sag`, [ADR-0058](adr/0058-language-server.md)) speaks LSP over
stdin and stdout. After each change it runs the front end on the program of the document, as
`sag check` does, with the open documents in place of their files (`Loader::overrides`), and
keeps the last analysis that reached the type checker for hover, definitions and completion
while the code being typed does not compile. For a file of a package, `lsp/package.sag` gives the loader
what Nova would: the dependencies of `Nova.toml`, `bindgen` for `build.sag` and the `OUT_DIR` of
each build script, running `nova check` when they never ran
([ADR-0112](adr/0112-language-server-packages-and-inlay-hints.md)); `lsp/hints.sag` gives the
inlay hints of inferred types. `lsp/positions.sag` converts LSP's UTF-16 columns
to byte offsets, `lsp/query.sag` finds the node under the cursor, `lsp/completion.sag` reads the
text before the cursor (a member after `.`, an item after `::`, an attribute after `@` and its
representation after `@repr(`, or a name; typing `(` asks only for the last), `lsp/tokens.sag` gives the names of paths their semantic tokens
([ADR-0059](adr/0059-language-server-paths-and-semantic-tokens.md)), and inside the
interpolations of format strings and templates also the bindings, fields and methods, which the
grammar would leave in the color of the string, and `lsp/json.sag` parses
and writes JSON. The VS Code extension starts
it (`editors/vscode/extension.js`).

## CLI

`sag fmt` formats files ([fmt.md](fmt.md)): it only lexes them, and parses before and after to
check the result. `sag build`, `sag run`, `sag check` (front end only, no C compilation), with `--emit-c` and
`--cc` (build and run only), `--diagnostic-format human|short`, and `sag run file.sag -- args`
to forward arguments to the program.

- `human` (default) renders multi-line diagnostics with source excerpts; `short` prints one
  line per diagnostic, `path:line:column: error[E0001]: message`, for tools and the test
  harness.
- Exit codes of `sag` itself: `0` success, `1` compilation failed or input unreadable, `2`
  invalid command-line usage. `sag run` returns the program's own exit code once it runs.

- The file given to `sag` is the program's root module; the modules it uses are loaded from
  its directory.
- `sag build main.sag` writes the executable next to the source (`main` / `main.exe`);
  `--emit-c` also writes `main.c` there (it includes `sagitario_runtime.h` from `runtime/`),
  and `main_ffi.c` when the program uses the FFI.
  `sag run` builds into a temporary directory that is removed afterwards.
- The driver stops after lexing or parsing if they report errors (an incomplete syntax tree
  would only cause confusing follow-up errors); otherwise resolution, type checking and flow
  analysis run together, so one run reports all their errors and warnings.
- Diagnostics are printed in source order. They carry secondary labels ("previous definition
  here", "expected because of this type"), notes and `help:` suggestions, including "a name
  with a similar spelling exists" for unresolved names. A label in another file (such as a
  private item's declaration) gets its own excerpt, introduced by `:::`.
- The human format is colored when stderr is a terminal; `NO_COLOR` disables and
  `CLICOLOR_FORCE=1` forces it. On Windows, colors are only used in terminals known to support
  ANSI codes (Windows Terminal, VS Code, MSYS2/mintty, ConEmu).
- A run with errors ends with `error: could not compile ... due to N previous errors`; a run
  with only warnings ends with `warning: ... generated N warnings`.
- Diagnostic codes are registered in `compiler/src/diagnostics/codes.sag`, with one range per
  phase.
