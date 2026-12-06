# 0128. Reference counts chosen by object

- Status: Accepted
- Date: 2026-12-06
- Implements: [ADR-0110](0110-the-core-in-sagitario.md) Q784 (atomic counts by type, as Rust's
  `Rc` and `Arc`)
- Refines: [ADR-0110](0110-the-core-in-sagitario.md) Q785 (what stays C)
- Roadmap: S3 of [`docs/roadmap-v2.md`](../roadmap-v2.md), the part "class instances and
  reference counts" of [ADR-0127](0127-the-order-of-the-core.md)

## Context

Until now a program using threads was compiled with `SAG_THREADS`, which made every reference count
atomic (ADR-0045, Q175). Q784 replaced that with counts chosen by type, as Rust's `Rc` and `Arc`.
An object's count is atomic when its type is `Send`, or when one of the objects of Q784 reaches
another thread without being `Send`: the closure given to `thread::spawn`, and the objects
`std::thread`, `std::sync` and `std::task` create. The kind is chosen when the object is created,
and the object keeps it.

Q784 left two questions open: how C represents a count that can be either kind, and where each
creation learns its kind. The core in Sagitario (ADR-0110) must also change counts without knowing
whether the program uses threads, since `Atomic<T>` cannot be a field of a `@repr(C)` struct
(ADR-0126).

## Decision

| # | Topic | Decision |
|---|---|---|
| Q880 | The C of a count | `sag_count` is a union of a `size_t` and an `atomic_size_t`. An object uses one member for its whole life: `shared`, initialized with `atomic_init`, when its count is atomic, and `plain` otherwise. No memory is read through the other member, so this is strict C11. |
| Q881 | Where the kind is | Class instances, lists, closures and boxes start with `sag_object`, which gains `bool shared`. Strings and `CString` are always `Send`, so their count is atomic exactly when the program uses threads. `StringBuilder` is never `Send`, so its count is always plain. Neither needs a field. |
| Q882 | The operations | `sag_count_init`, `sag_count_inc`, `sag_count_dec`, `sag_count_get` and `sag_count_inc_nonzero` take the count and its kind, and are `static inline` in the header. With `SAG_THREADS` they branch on the kind; without it they are plain, so a program without threads pays nothing, as before. `sag_object_retain` and `sag_object_release` call them with the object's `shared`. The core calls them by their symbols, as the functions of the runtime (Q785): counting is part of the generated code. |
| Q883 | What is shared | In a program using threads, a class instance is created shared when its class is `Send` or is declared in `std::thread`, `std::sync`, `std::task` or `std::sys`, which declares the classes of their threads and locks (`ThreadData`, `Lock`), and the prelude's `Task`, which `std::task` completes from its threads. The kind belongs to the class rather than to the place that creates the object, so one `sag_new_cN` serves every creation. A closure's environment is shared when every captured value is `Send`, which covers the closure given to `thread::spawn` (`E0333`), or when the closure is written in one of those modules. A box (a struct or enum in an interface value) is shared when its type is `Send`. Lists are never `Send`, and are created plain. The runtime's own objects of tasks across threads are shared. The compiler computes the kinds per class, closure and boxed type, and the C passes them to `sag_object_init`. |
| Q884 | `SAG_THREADS` | It still marks a program using threads: atomic counts for strings, `CString` and the runtime's counters, thread-local state, and the runtime's threads. It no longer makes every count atomic. |
| Q885 | Checks | The harness's tests with threads run under ThreadSanitizer: an object reaching another thread with a plain count is a data race it reports, as Q784's consequences ask. |

## Alternatives considered

- **Two types, `sag_count` and `sag_shared_count`, chosen by the C type of each object**: the
  generated code shares one `sag_object` header and one `retain` for every class, list and
  closure, and an interface value does not know its object's class.
- **The kind in a bit of the count**: it saves a field, but every operation would mask and shift,
  and the atomic operations would have to keep the bit.
- **Relaxed atomic operations for plain counts**: they still cost an atomic instruction on x86-64
  and ARM, which is what Q784 saves.

## Consequences

- `sag_object` grows by the size of its alignment (8 bytes on 64-bit systems).
- In programs using threads, objects that never leave their thread (lists, closures capturing
  them, classes with `var` fields) count without atomic instructions.
- Moving class instances to the core can use these functions without atomic fields in
  `@repr(C)` structs.
