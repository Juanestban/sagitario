# 0127. The order of the core's parts

- Status: Accepted
- Date: 2026-12-06
- Supersedes: [ADR-0110](0110-the-core-in-sagitario.md) Q788 (the order of the parts)
- Roadmap: S3 of [`docs/roadmap-v2.md`](../roadmap-v2.md)

## Context

ADR-0110 moves the runtime's core to `std::core` one part at a time, in the order of Q788:
hashing and order, panics, the debug form and printing, `CString`, strings and parsing,
`StringBuilder`, slices, lists, class instances and reference counts, statics, threads, tasks, the
lifecycle. The first three parts are done.

`CString` cannot move whole in that order. Creating, retaining and releasing a `CString` changes a
`sag_count`, which is atomic or plain depending on `SAG_THREADS`. The core is compiled once, without
knowing which, until counts become atomic by type (Q784), which is the part of reference counts.
`string_from_c` also creates a `String` through `sag_sb_finish`, which is part of strings and
`StringBuilder`. The parts that follow have the same problem.

The user chose (2026-12-06) to move, in each part, what neither creates nor counts objects, and to
leave the rest for the part of reference counts.

## Decision

| # | Topic | Decision |
|---|---|---|
| Q878 | Order | The parts keep the order of Q788. In each part, the functions that neither allocate an object nor change a count move to `std::core` with that part: comparisons, searches, validation, decoding, and the checks that panic. Those that create, retain or release objects (`sag_cstring_new`, views and copies of strings, `sag_sb_finish`...) stay C until the part of class instances and reference counts. That part brings Q784 and then moves them all, before statics. |
| Q879 | The C left | Functions still in C call those moved to the core through the symbols the header declares, as the generated code does. A helper that was `static` in C and is now in the core gets a declaration in the header. |

## Alternatives considered

- **The part of reference counts first**, with Q784, and then Q788's order: each part would move
  whole, but the largest and riskiest part of S3 would come before the simple ones.

## Consequences

- `runtime/sagitario_runtime.c` shrinks part by part, but until reference counts it keeps the
  functions that create objects.
- The roadmap's status of S3 names, per part, what has moved.
