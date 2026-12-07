# 0129. The core complete: what stays C, floats, `black_box`, and no runtime source

- Status: Accepted
- Date: 2026-12-07
- Implements: [ADR-0110](0110-the-core-in-sagitario.md) Q786 (the runtime's C source is deleted)
- Refines: [ADR-0110](0110-the-core-in-sagitario.md) Q785 (what stays C), and the implementation
  of [ADR-0090](0090-benchmarks.md) Q596 (`black_box`)
- Roadmap: S3 of [`docs/roadmap-v2.md`](../roadmap-v2.md), whose acceptance asks that what stays C,
  besides the generated code and the system's C library, be listed here with its reason

## Context

Every part of ADR-0127's order is in `std::core`: hashing and order, panics, the debug form and
printing, strings, their API and parsing, `StringBuilder`, `CString`, class instances and
reference counts, lists, slices, statics, threads, tasks and the lifecycle. Two pieces were left:
formatting floats, written with C's `printf`, and `std::hint::black_box`, whose C wrote the address
it receives to a `volatile`. With them in the core, `runtime/sagitario_runtime.c` holds nothing.

S3's acceptance asks for the runtime to be Sagitario code, with what stays C besides the generated
code and the system's C library listed in its record. Q785 named the header's types and `static
inline` functions, but moving the parts added inline functions for other reasons.

## Decision

| # | Topic | Decision |
|---|---|---|
| Q886 | What stays C | `runtime/sagitario_runtime.h`, which the generated code includes, and nothing else. It holds the C types of Sagitario's values and these `static inline` functions. **Arithmetic and counts** (Q785, Q882): checked arithmetic and the counts, atomic or plain by object, which inlining keeps cheap. **Calls through function pointers**: `sag_object_run_drop`, `sag_list_drop` and `sag_list_init_header`, `sag_fnval_call`, `sag_task_frame_drop`, and `sag_task_job_drop`, `sag_task_job_run`, `sag_task_job_init_header` and `sag_task_job_start`. The core's functions take its `@repr(C)` structs (`RawObject *`), and the generated code's take the header's types (`sag_object *`). Calling one through a pointer of the other type is undefined in C11, and UBSan's `-fsanitize=function` reports it, so these call or take such pointers with the header's types. **Atomic members**: `sag_static_stage`, `sag_static_owner` and `sag_static_set`, because `Atomic<T>` cannot be a field of a `@repr(C)` struct (ADR-0126), and `sag_send_shared`, which reads `SAG_THREADS`. |
| Q887 | Formatting floats | `sag_sb_push_f64`, `sag_sb_push_f32` and `sag_float_format` are in the core, with the algorithm the C had: C's `snprintf` (`%.*e`, `%.*f`), a variadic function of the C library ([ADR-0103](0103-build-scripts-and-binding-generation.md), Q720), and `strtod` give the digits and read them back, and the core keeps the fewest that read back as the value. The output does not change. |
| Q888 | `black_box` | `sag_black_box` is in the core. The generated code calls it through the function `@export` writes in the FFI unit (Q789), another translation unit, which C cannot see into without link-time optimization: Q596 holds as before. Its body stores the address in a static `Atomic<usize>` with relaxed ordering. That store compiles to a plain store, as the `volatile` one did, and keeps the function from being empty. |
| Q889 | No runtime source | As Q786 decided, `runtime/sagitario_runtime.c` and its copy in `bootstrap/` are deleted. The driver no longer embeds or compiles it, and stage 0 of the bootstrap compiles only the seed. The seed is regenerated, because the driver it carries changed. `sag_env_init` is gone: `sag_rt_init`, in the core, gives the arguments to `std::sys` itself. |

## Alternatives considered

- **Formatting floats without `printf` (Ryu, Grisu, or Dragon4 with a fallback)**: it would save a
  call to the C library, which S3's acceptance allows. The output must match `snprintf`'s
  correctly rounded digits, so it is a separate change, with its own tests, that can come later.
- **A `volatile` in Sagitario for `black_box`**: new semantics, and not needed. The call already
  crosses a translation unit, as it always did.
- **Keeping an empty `sagitario_runtime.c`**: one more file for every program to compile and the
  driver to carry, for nothing.

## Consequences

- Every program compiles its C, its FFI units and the header: no runtime library is linked.
- A change of the core is a change of `std`: it shows in every program's C and in the dumps, which
  the harness compares.
- The `@cfg(windows)` code of the core has been type-checked when the Windows seed was generated,
  but not yet compiled by a C compiler; the CI of Windows is the first to do it.
