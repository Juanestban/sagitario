# 0126. Atomic statics, and panics in the core

- Status: Accepted
- Date: 2026-12-06
- Amends: [ADR-0087](0087-atomic-storage-and-std-sync.md) Q566 (where `Atomic<T>` may be) and
  Q569 (when `<stdatomic.h>` is included)
- Roadmap: S3 of [`docs/roadmap-v2.md`](../roadmap-v2.md), the part "panics" of
  [ADR-0110](0110-the-core-in-sagitario.md) Q788

## Context

The second part of S3 moves panics from `runtime/sagitario_runtime.c` to `std::core`:
`sag_panic`, `sag_panic_at`, `sag_panic_str_at` and `sag_index_out_of_bounds`. They print the
message to stderr and end the program with the exit code 101. With threads, only the first thread to
end the program prints and exits; the others wait until the program is gone, so two threads never
print a panic or call `exit` at once. The runtime keeps that order with a `static atomic_flag`.

The core cannot write that flag. `Atomic<T>` may only be the type of a `const` field of a class
(Q566), and the core cannot use classes, since they are counted (ADR-0110, Q782). The counts of
objects that the core implements later (Q784) need atomics in the core too.

The user chose (2026-12-06) to let the modules of `std` declare a `static` of type `Atomic<T>`.

## Decision

| # | Topic | Decision |
|---|---|---|
| Q872 | Where it may be | Besides a `const` field of a class (Q566), `Atomic<T>` may be the type of a `static` in a module of `std`. A `static` has one address and is never copied, which is what an atomic needs. `static var`, `@thread_local` and a C global (`extern "C" { static ... }`) cannot have the type, since a `static var` can be assigned and a value per thread is not shared. The error is `E0339`, as elsewhere. Only `std` names `Atomic`, so a program reaches neither the type nor the error. |
| Q873 | Its value | The value is `Atomic::new(value)`, where `value` is a constant expression (the rules of `const`, Q527). The compiler computes it, so the static is never computed on its first use and is ready before `main`. Another value is an error (`E0339`). The C is `static _Atomic(T) NAME = value;`. |
| Q874 | Use | As a field (Q567): only through its methods (`ENDING.swap(true, order)`). Naming it for anything else is `E0339`. It is `Send`, since threads share it. |
| Q875 | The C | `<stdatomic.h>` and the macros of `Atomic`'s operations are part of every program, whether or not it uses threads. `SAG_THREADS` now chooses only whether counts are atomic, so a static atomic does not make a program's counts atomic. `cl` always gets `/experimental:c11atomics` for C, in the driver and in `bootstrap/build.ps1`. |
| Q876 | Panics in the core | `std::core` exports `sag_panic`, `sag_panic_at`, `sag_panic_str_at`, `sag_index_out_of_bounds` and `sag_end_begin`, which starts ending the program and is still called by the runtime's `sag_process_exit`. `sag_end_begin` swaps a static `Atomic<bool>`. The first thread flushes C's streams and goes on. A thread that finds the flag already set sleeps forever, as before, through `std::sys::sleep_nanos`. The message is written to C's `stderr` (`std::sys::stream(2)`) with `fwrite`, without `printf`: `panic: message` or `panic at file:line: message`, then `exit(101)`. The text of each panic stays the same. |
| Q877 | The editor | Nothing new: `Atomic` and `std::core` exist only for `std`. |

### Example

```sag
// In compiler/std/core.sag.
static ENDING: Atomic<bool> = Atomic::new(false);

@export("sag_end_begin")
extern "C" fn end_begin() {
  if ENDING.swap(true, SEQ_CST) {
    loop {
      sys::sleep_nanos(1_000_000_000);
    }
  }

  unsafe { sys::fflush(0 as *mut c_void); }
}
```

## Alternatives considered

- **Atomic intrinsics on raw pointers (`*mut T`)**, as Rust's `core::intrinsics::atomic_*`: they
  are more general, but C11 has atomic operations only on `_Atomic` objects, and converting a
  plain pointer to an `_Atomic` one is not strict C11. ADR-0087 avoided it for that reason.
- **`sag_end_begin` left in C**, as an exception that S3's record names: the runtime would keep
  code that is not the header's, against the acceptance of S3.
- **`SAG_THREADS` for programs with a static atomic**: the core is in every program, so every
  program would get atomic counts.

## Consequences

- Every program includes `<stdatomic.h>`. Every supported C toolchain has it; `cl` needs the
  option of Q875.
- Sagitario cannot declare that a function never returns, so the core's panics return `()` and
  end with C's `exit`; the header keeps declaring them `_Noreturn` for the generated code. Their
  fixed texts are arrays of characters, since the core has no strings (Q782).
- Panics no longer use `printf`. A panic of the core itself (out of memory, a capacity overflow)
  calls the same Sagitario functions.
- The core's counts (Q784) can use the same statics, and atomic fields of `@repr(C)` structs if
  they need them, which would be a record of their own.
