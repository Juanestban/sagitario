# 0113. Faded files outside the program, and the C types in completion

- Status: Accepted
- Date: 2026-12-04
- Refines: [ADR-0111](0111-modules-as-rust.md) (Q797, the hint on a file no `mod` reaches),
  [ADR-0109](0109-language-server-members.md) (what completion offers after `::`)

## Context

A file that no `mod` declaration reaches got a hint at its first character, easy to miss: its
code looked like code the program compiles. rust-analyzer fades code the compiler does not see.

After `std::ffi::`, completion offered `Library` and `string_from_c`, but not the C types
(`c_int`, `c_char`...) nor `CString`: the compiler provides them, so no source declares them, and
their hover said nothing of the type each stands for.

## Decision

| # | Topic | Decision |
|---|---|---|
| Q806 | Files outside the program | The hint of Q797 covers the whole text of the file and carries the tag `Unnecessary` (LSP's `DiagnosticTag` 1), so editors fade the file as unused code, as rust-analyzer fades inactive code. |
| Q807 | `std::ffi` | After `std::ffi::` (and `ffi::` once imported), completion offers the C types and `CString`, with their meaning (docs/spec/10-ffi.md#stdffi) as documentation and `type c_int = i32` as detail; hover on a C type shows the same. The alias shown is the one of 64-bit Linux and macOS; the documentation says where it differs. |

## Alternatives considered

- **Decorations in the extension**: the fading would only exist in VS Code, and the extension
  would have to know the module tree; the tag works in every LSP client.
- **Declaring the C types in `std/ffi.sag`**: they depend on the target, which the compiler
  already knows; the table of the server is enough for the editor.

## Consequences

- Opening an orphan file shows all of it faded, with the `mod` that would add it on hover.
- The C types are found by completion like any other item of `std::ffi`.
