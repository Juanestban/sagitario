# Requirements before Luna Engine

Luna Engine is a game engine in the style of Facepunch's s&box, built apart from the language
([ADR-0084](adr/0084-a-complete-language-and-the-engine-apart.md), [engine-roadmap.md](engine-roadmap.md)):

| s&box | Luna Engine |
|---|---|
| Source 2 renders, plays sound and reads input | [sokol](https://github.com/floooh/sokol), C headers bound through the FFI |
| C# components on GameObjects of a scene | Sagitario classes on GameObjects of a scene |
| Razor (`.razor`: HTML with C#) and SCSS for the user interface | HTML and CSS (or SCSS) files, laid out by the engine and drawn with sokol |
| Hot reload of the code, the properties of components in the editor | The same, as the requirements below allow |

This file lists what Sagitario needs before that project starts, so that a package of Luna uses
sokol without editing generated bindings, without C shims written by hand and without workarounds
in the compiler. It describes the state of the compiler of 1.1.0. Its findings were checked with
small programs and a header written like sokol's (`sapp_desc`, `sg_range`, `sg_image_data`, a
uniform block of `sokol-shdc`). The real sokol headers were not compiled: that is the first
acceptance test below.

## What sokol is, and what it is not

sokol is a set of single-file C libraries:

- `sokol_app.h`: windows, the frame loop and input on Windows, Linux, macOS, Android, iOS and the
  web.
- `sokol_gfx.h`: a GPU API over OpenGL 4.1 or GLES3, Direct3D 11, Metal and WebGPU.
- `sokol_glue.h`, `sokol_log.h`, `sokol_time.h`, `sokol_audio.h`, `sokol_fetch.h` and
  `sokol_args.h`: the glue between them, logging, time, audio output, asynchronous file loading,
  and arguments.
- Utilities: `sokol_gl.h` (immediate-mode lines and triangles), `sokol_debugtext.h`,
  `sokol_shape.h`, `sokol_fontstash.h` (text through fontstash), `sokol_imgui.h` and
  `sokol_nuklear.h`.
- `sokol-shdc`: compiles one GLSL source to the shaders of every backend, as a C header.

**sokol has no HTML or CSS.** Neither does Source 2 give them to s&box: its interface is a system of
panels written by Facepunch, with a layout of its own and SCSS. Luna has to build its interface in
the same way (see [the interface](#the-interface-html-and-css-on-sokol)). Most of that work is
engine code, not language features.

## What already works

These were checked with programs compiled by `sag` 1.1.0:

| Need of sokol | State |
|---|---|
| `@repr(C)` structs nested in structs, with fixed arrays (`sg_vertex_attr_state attrs[16]`) | Works; `desc.layout.attrs[0].format = 3` changes them in place |
| Zero initialization, as `(sg_desc){ .width = 640 }` in C | Works: `SappDesc { width: 640, ..unsafe { mem::zeroed() } }` |
| Callbacks in structs (`init_cb`, `frame_userdata_cb`, `event_cb`) | Works: `Option<unsafe extern "C" fn(..)>` holds an `extern "C" fn` of the program |
| Handles returned by value (`sg_buffer sg_make_buffer(...)`) and descriptions by pointer | Works |
| `bool`, `size_t`, `uint32_t`, `const char*` and `const void*` fields | Works |
| `SOKOL_NO_ENTRY` and `sapp_run(&desc)` from Sagitario's `main` | Possible: `main` is C's `main` |
| `sokol` functions in a C source with `SOKOL_IMPL` | Works with a C file of `#define`s and `#include`s in `[link] sources` (Linux, Windows) |
| The backend of each system | `@cfg(target_os = ...)` in Sagitario, and build scripts that read `TARGET` and print `nova::link-source=` and `nova::link-lib=` |
| Bindings of the headers | `nova bindgen` and `bindgen` translate sokol-like headers, but see R3 and R5 |
| Math with operators (`Vec3 + Vec3`, `Mat4 * Vec4`) | Works: operator overloading through `Add`, `Mul`... |
| Components with a base class | Works: `abstract class Component` with `abstract`/`override` methods, `weak` references to parents |
| Asset loading on threads | `std::thread`, `Send`, `Mutex`, channels and atomics |
| `async` code (`await task::sleep(...)`) | `async fn`, `Task<T>`, on a single-threaded executor; but see R8 |
| Debugging Sagitario code | The generated C has `#line` directives, so debuggers show `.sag` lines |
| Build time | A small program builds in about 0.4 s |

## What is missing

Priorities:
- **P0** blocks the first triangle drawn with sokol on the three desktop systems.
- **P1** has a workaround, but the engine would be built around that workaround.
- **P2** is needed later: by the editor, by hot reload, or to publish games.

Each one needs its own ADR and spec update, as `CONTRIBUTING.md` asks.

### P0

R1, R2 and R3 are done
([ADR-0119](adr/0119-linking-for-apple-and-raw-arguments.md)); per-source defines, optional in R2,
are not.

**R1. Objective-C sources in Nova (macOS, iOS). Done.** On Apple systems the implementation of
`sokol_app.h` and `sokol_gfx.h` (Metal or GL) must be compiled as Objective-C. Nova compiles
every source of `[link] sources` and `nova::link-source` as C11 (`-std=c11`). Nova needs to
compile `.m` files as Objective-C (`-x objective-c`, with `-fobjc-arc` where asked), on macOS and
iOS only.

**R2. Frameworks and linker arguments in Nova. Done.** sokol on macOS links `Cocoa`, `QuartzCore`,
`Metal` and `MetalKit` (or `OpenGL`), which are passed as `-framework Name`. Nova's `libraries` only
writes `-lname`, and there is no directive for any other argument. Needed:

- `frameworks = [...]` in `[link]` and `nova::link-framework=NAME`;
- a general `nova::link-arg=ARG`, for example to make a Windows game a GUI program without a console
  (`/SUBSYSTEM:WINDOWS` or `-mwindows`);
- per-source defines and flags (`nova::link-source` with `-D`), so that the backend is chosen
  without a C file per backend. This one is optional: a C file of `#define`s works today.

**R3. Arrays of arrays in `@repr(C)`. Done.** C's `T name[A][B]` is a field of sokol's structs
(`sg_range subimage[SG_CUBEFACE_NUM][SG_MAX_MIPMAPS]` in the versions of `sokol_gfx.h` that
declare it so). The FFI has the same need in other libraries. `bindgen` already translates it to
`[[T; B]; A]`, but the compiler rejects that type in a `@repr(C)` field with `E0322`. As a result,
bindings that `nova bindgen` writes do not compile. The compiler must accept and lay out nested
arrays as C does, which also makes `bindgen` and the compiler agree.

### P1

**R4. Class instances as `void*`. Done** ([ADR-0120](adr/0120-engine-language-features.md), Q841:
`mem::into_raw`, `mem::borrow_raw`, `mem::from_raw`). sokol passes context to callbacks through
`void* user_data` (`sapp_desc`, `saudio_desc`, `sfetch_request_t`). A class instance cannot become
a pointer: `game as *mut c_void` is `E0305`. The spec mentions manual retain and release of class
references inside `unsafe` (F2), but no function provides them. Rust's `Rc::into_raw` and
`Rc::from_raw` are the model: an `unsafe` way to turn an instance into a pointer that holds one
reference, and to take it back. Workaround: a `static var` with the engine's state, as the spec
suggests for callbacks without context. That allows only one engine per process.

**R5. Shaders of `sokol-shdc`. Done** (ADR-0120, Q842–Q843: `@repr(C, packed)`,
`@repr(C, align(N))` and `bindgen`'s `wrap_static_fns`; the third point, a format of `sokol-shdc`
for Sagitario, is left to sokol). Its C output, `--format sokol`, has two shapes Sagitario cannot
use:

- The descriptions of the shaders are `static inline` functions (`triangle_shader_desc(backend)`),
  which `bindgen` leaves out, since they have no symbol.
- Uniform blocks are structs under `#pragma pack(1)` with an alignment of 16, which `bindgen` makes
  opaque. The program cannot fill them.

Needed, in order of preference:

1. `@repr(C, packed)` and `@repr(C, align(N))` in the language, and `bindgen` laying them out.
2. A `bindgen` option that writes C wrappers with a symbol for `static inline` functions, as Rust
   bindgen's `--wrap-static-fns`, compiled with the package.
3. Later, an output format of `sokol-shdc` for Sagitario, as it has for Zig, Odin, Rust, Nim, D,
   Jai and C3. That is a contribution to sokol, not to Sagitario.

Workaround: compile the `--format sokol_impl` output in a C source, wrap each description in a
function written by hand, and declare the uniform blocks by hand as `@repr(C)` structs of `f32`
arrays of the same size.

**R6. Runtime type tests and downcasts. Done** (ADR-0120, Q844–Q845: `is`, `as` and
`std::any::TypeId`). s&box finds components by type:
`GetComponent<T>()`, `Components.GetAll<T>()`. A list of `Component` must answer "is this a
`Rigidbody`?" and give it back as one. The spec says: "There is no downcast in the MVP." Needed:

- a test and a checked conversion from a class to a subclass, or from an interface to a class,
  in a form the language decides (as C#'s `is` and `as`);
- an identity of types usable as a map key (as Rust's `TypeId`), for systems keyed by type.

Workaround: each component returns an enum value or a string naming its kind, and the engine
converts through `match`. That is error-prone and closed to new components.

**R7. Reflection and user attributes. Done** ([ADR-0121](adr/0121-decorators-and-cpp-sources.md),
Q847–Q850: decorators as TypeScript's, with `std::reflect`). In s&box, `[Property]` shows a field in the editor and
saves it in the scene, and `[Sync]` replicates it over the network. Both rest on reflection.
Sagitario's attributes are a closed set (`@cfg`, `@default`, `@export`...), so `@property` is a
compile error, and the program cannot list its fields at run time. `{:?}` writes them, but as text
only. Needed, one of these:

- compile-time reflection: the fields of a type with their names, types, offsets and attributes,
  plus user attributes that carry no meaning to the compiler;
- procedural macros or derive macros (Rust's `#[derive(Serialize)]`), which generate the code that
  saves and edits each type. `macro_rules!` cannot do this, since it cannot read a type's fields.

Workaround: each component writes its own `save`, `load` and `properties` methods.

**R8. Running tasks from the frame loop. Done** (ADR-0120, Q846: `task::run_until_stalled()`). s&box components use `async` code
(`await Task.DelaySeconds(1)`) that advances with the game's frames. Sagitario's executor runs
through `task::block_on`, which blocks. The engine needs to poll the executor once per frame
without blocking (as `run_until_stalled`), and to put new tasks on it.

**R9. C++ sources in Nova. Done** (ADR-0121, Q851: C++20). Several libraries a game engine binds are C++ behind a C interface:

- Dear ImGui through `cimgui`, for `sokol_imgui.h`;
- Yoga, a flexbox layout;
- RmlUi and litehtml, HTML and CSS renderers;
- Jolt Physics through its C interface.

Nova compiles C11 only. It needs to compile `.cpp` sources with the C++ compiler matching the C
one, and link the C++ library. Box2D 3, miniaudio, the stb libraries, cgltf and fontstash are C,
and work today.

**R10. The cost of atomic reference counts. Done** (ADR-0122, Q852 and Q853: atomic counts were
about 2× slower on 20000 instances; only `@any_thread` callbacks make them atomic, and the others
check that they run on the main thread). Using an `extern "C" fn` as a value makes the whole
program count references atomically, since C might call it from another thread. Every sokol program
does this for its callbacks. Atomic counts are slower than plain ones in the hot code of a frame.
First measure it on a sample with many class instances. If the cost matters, make it narrower, for
example by declaring that a callback runs on the main thread only.

### P2

**R11. Hot reload of game code. Done in Sagitario** (ADR-0123: plugins sharing the runtime,
`TypeId` and classes across binaries, `reflect::fields`; the reload loop itself is Luna's).
s&box recompiles C# when a file is saved, and keeps the scene.
For Luna, the game's packages must build as a dynamic library that the engine loads and unloads
(`std::ffi::Library` exists), sharing Sagitario values across the boundary. Today each binary has
its own copy of the runtime, so classes, `String` and `List` cannot cross. Needed:

- a dynamic Sagitario library that shares the runtime of the program loading it, as Rust's
  `dylib` (or a runtime built as a shared library);
- a stable layout of the types crossing between them;
- state carried across reloads, through R7's serialization.

Until then, the game and the engine are built together into one program by Nova, and a change
restarts it, which takes about a second.

**R12. The web target. Out of scope.** sokol runs in browsers through Emscripten (WebGL2 or
WebGPU), but Luna does not target the web: no `wasm32` target is planned for it.

**R13. Smaller needs, by the order the engine will meet them. Done** (ADR-0122: `pro`, `std::simd`,
`nova package` for an APK or a `.app`, and sandboxed packages).
- `protected` members for the base classes of the engine (deferred since the MVP).
- SIMD types for math and skinning.
- Packaging Android (APK with a `NativeActivity`, which `sokol_app.h` uses) and iOS (an Xcode
  project), from [engine-roadmap.md](engine-roadmap.md#g9-shipping-games).
- Restricting what downloaded game code may call, as s&box whitelists APIs. This is only needed if
  Luna runs other people's games.

## The interface: HTML and CSS on sokol

This is engine work, done with what the language has, plus R7 for binding the markup to
components:

1. **Markup and styles.** A parser of an HTML subset (elements, attributes, text), and of CSS or
   SCSS (selectors, cascade, variables, nesting), written in Sagitario. Files are reloaded when
   they change.
2. **Layout.** Flexbox, as s&box's panels: written in Sagitario, or Yoga through its C interface
   (R9).
3. **Text.** Fonts with `stb_truetype` through `sokol_fontstash.h`, which is C.
4. **Drawing.** Boxes with rounded borders, backgrounds, images and text, batched into
   `sokol_gfx` draws or `sokol_gl.h`, with the shaders of R5.
5. **Binding to code.** Razor mixes C# into HTML. Luna has two ways:
   - a build script (`build.sag`) translates the markup into Sagitario code included with
     `include!`, which works today but is not hot-reloaded;
   - events and values bound by name at run time (`onclick="Jump"`), which needs R7.

RmlUi, a C++ library of HTML and CSS for games, avoids steps 1 to 4, at the cost of R9 and a C
interface written for it.

## Order

1. **R1, R2 and R3.** Then the acceptance below.
2. **R4, R5, R6 and R8** (done), which shape the engine's core: the application, the renderer, the
   components and the scripts.
3. **R7** and **R9** (done), before the editor and the saving of scenes, and for ImGui, Yoga or
   RmlUi.
4. **R10**, measured once a sample exists.
5. **R11 and R13**, with the phases of the engine that need them.

## Acceptance

Before Luna starts, a Nova package in the harness, `tests/sokol` or an example package:

- vendors the sokol headers;
- generates their bindings with `bindgen` in `build.sag`, without editing them;
- opens a window with `sokol_app.h` and draws a triangle with `sokol_gfx.h`, using a shader of
  `sokol-shdc` and a uniform block;
- reads the keyboard and the mouse;
- ends cleanly.

It must build and run on Windows (D3D11), Linux (OpenGL) and macOS (Metal). CI builds it on the
three, and runs it where a display exists.
