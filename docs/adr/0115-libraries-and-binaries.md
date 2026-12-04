# 0115. A library and programs in one package

- Status: Accepted
- Date: 2026-12-04
- Refines: [ADR-0040](0040-nova-package-manager.md) (a package is a program or a library),
  [ADR-0042](0042-library-outputs-and-linking-c.md) (`[library]`),
  [ADR-0112](0112-language-server-packages-and-inlay-hints.md) (the program of a file)

## Context

A package was a program (`src/main.sag`) or a library (`src/lib.sag`), never both. A tool with
reusable code needed two packages, and a package could have only one program. Cargo packages
have a library and any number of binaries, which use the library by the package's name, and
`Cargo.toml` describes them with `[lib]` and `[[bin]]`.

## Decision

| # | Topic | Decision |
|---|---|---|
| Q812 | Layout | A package has at most one library and any number of programs, and at least one of them (`N0009`). The library is `src/lib.sag`; the programs are `src/main.sag`, named as the package, `src/bin/<name>.sag` and `src/bin/<name>/main.sag`, named `<name>`, as Cargo finds them. |
| Q813 | `[lib]` | `[lib]` replaces `[library]` (an error that names the new table): `path`, the root of the library, and `outputs`, as before. `[lib]` without a library is `N0015`. The name other packages and the programs import the library by stays the package's name: renaming it is left for later. |
| Q814 | `[[bin]]` | Each `[[bin]]` has a required `name` (an executable's name: ASCII letters, digits, `_`, `-`) and an optional `path`. A `[[bin]]` named as a program found in `src/` replaces its root; any other adds a program, whose default root is `src/bin/<name>.sag`, `src/bin/<name>/main.sag` or, for the package's name, `src/main.sag`. A root that does not exist is `N0016`; two with one name `N0002`. The TOML subset of `Nova.toml` gains arrays of tables (`[[name]]`) for it; `[bin]` and `[[lib]]` are `N0005`. |
| Q815 | Programs and the library | A program sees the package's library as one more dependency named as the package, with the package's dependencies, and its `OUT_DIR`: it uses its public items as other packages do. Other packages depend on the library only; a package without one is still `N0012` as a dependency. |
| Q816 | Commands | `nova check` checks the library, then each program, stopping at the first that fails, so the library's errors are reported once. `nova build` builds every program into `target/<profile>/<name>`, and the library's C outputs when the package has no programs or `[lib] outputs` is written. `nova run` runs the only program, or the one `--bin <name>` chooses; with several and no `--bin` it is an error listing them. `--bin` restricts `build` and `check` too. iOS still builds only the library. |
| Q817 | Language server | A file of `src/bin/<name>` is analysed with its program; any other file of `src`, with the library when it reaches the file, else with `src/main.sag`. The programs see the library as Nova gives it. A `[[bin]]` whose root lies outside `src/bin` is analysed as a lone file for now. |

## Alternatives considered

- **Keeping one kind per package and a workspace for both**: more manifests for the common case
  of a tool with a library; Cargo's layout is the one Rust users expect.
- **Building the library's C outputs always**: a library meant for its programs would warn that it
  exports nothing on every build.
- **`[lib] name`**: renaming the path root of a library also renames it for every dependent; left
  for when someone needs it.

## Consequences

- `[library]` must be renamed `[lib]`.
- A package can ship several executables, built and checked together.
