# 0119. Objective-C sources, frameworks, linker arguments and arrays of arrays in C layouts

- Status: Accepted
- Date: 2026-12-04

## Context

Luna Engine draws with sokol (docs/requirements-engine.md, R1–R3). On macOS and iOS,
`sokol_app.h` and `sokol_gfx.h` with Metal are implemented in Objective-C: the file that defines
`SOKOL_IMPL` must be compiled as Objective-C, and the program linked with the frameworks `Cocoa`,
`QuartzCore` and `Metal`. `[link]` compiled C sources only and passed `-l` libraries only, so a
package could neither compile that file nor link those frameworks, nor pass the linker an option
such as `/SUBSYSTEM:WINDOWS`. And the uniform blocks of shaders hold matrices, `float mvp[4][4]`,
which `bindgen` declares as `[[f32; 4]; 4]`: a field that `@repr(C)` rejected (`E0322`), since an
array was FFI-safe only when its element was a C type that is not an array.

## Decision

| # | Topic | Decision |
|---|---|---|
| Q836 | Objective-C sources | `sources` of `[link]` and `nova::link-source=` take `.m` files beside `.c` files. They are compiled with `-x objective-c -fobjc-arc` and the options of C sources (`-std=c11`, the mode and the sanitizers), as Xcode compiles Objective-C. Only targets of Apple build them: for another target, a `.m` source is an error before the C compiler is looked for, whose help is to add it from a build script when `TARGET` is a target of Apple. |
| Q837 | Frameworks | `frameworks = ["Cocoa", ...]` in `[link]`, and `nova::link-framework=NAME` from a build script, link `-framework NAME`, once per name in the whole program, after the libraries. Names are checked as library names. Only targets of Apple link them: for another target, a framework is an error as in Q836. |
| Q838 | Linker arguments | `nova::link-arg=ARG` from a build script passes `ARG` to the linker as written, after every other argument (after `/link` with `cl`), so a package chooses what only its target knows. It is not a key of `[link]`: arguments depend on the target, which build scripts see in `TARGET`. An empty value is an error of the build script. |
| Q839 | Command line | `sag` takes `--link-framework <name>` and `--link-arg <arg>`, as it takes `--link-lib`; Nova passes them. |
| Q840 | Arrays of arrays in C layouts | A field of a `@repr(C)` struct or union may be an array whose element is an array of a C type, at any depth: `[[f32; 4]; 4]` is C's `float m[4][4]`, row by row with no padding between rows. A parameter or result still cannot be an array. An array of length 0 at any depth stays an error (`E0322`). |

## Alternatives considered

- **Compiling every source as Objective-C on Apple targets**: C sources would change meaning
  (`id`, `@` and the Objective-C keywords) depending on the target.
- **`-lobjc` and the frameworks always on macOS**: every program would load the Objective-C
  runtime and Cocoa. ARC objects need no `-lobjc`: the frameworks bring the runtime.
- **`args` in `[link]`**: a manifest is the same for every target, and most linker arguments are
  of one (`-Wl,...` for clang, `/...` for `link.exe`). Build scripts see `TARGET`.
- **Arrays of arrays laid out as one flat array**: C writes `float m[4][4]`, and `bindgen` keeps
  its shape; Sagitario's arrays of arrays already have that layout.

## Consequences

- A package with sokol compiles `sokol.m` on Apple targets and `sokol.c` on the others from its
  build script, and links `Cocoa`, `QuartzCore` and `Metal` there.
- Uniform blocks written by `sokol-shdc` and bound by `bindgen` with matrices are `@repr(C)`
  structs Sagitario fills and passes to `sg_apply_uniforms`.
