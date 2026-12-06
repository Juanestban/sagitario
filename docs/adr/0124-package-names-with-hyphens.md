# 0124. Package names with hyphens

- Status: Accepted
- Date: 2026-12-05
- Supersedes: the name rule of Q118 in [ADR-0040](0040-nova-package-manager.md)

## Context

Q118 required a package's name to be a snake_case identifier, since dependencies are path roots.
Cargo lets crates be named `my-app`, the common style of package names, and imports them as
`my_app`; the game engine is meant to be the package `luna-engine`.

## Decision

| # | Topic | Decision |
|---|---|---|
| Q863 | Names | A package's name has lowercase ASCII letters, digits, `_` and `-`, and starts with a letter (`N0006` otherwise). |
| Q864 | Path root | Code imports a package by its name with `_` for each `-`, as Cargo does: `luna-engine` is `use luna_engine::Engine`. That identifier must not be a keyword nor `pkg`, `self`, `super`, `std` or `prelude`. |
| Q865 | Where each form is used | `Nova.toml` (`name`, the keys of `[dependencies]`), the messages of Nova, `NOVA_PKG_NAME` and `--trust` use the name as written; `--trust` also accepts the identifier. Programs keep the name (`target/debug/my-game`); libraries and their headers take the identifier (`libluna_engine.a`, `luna_engine.h`), as Cargo names `libluna_engine.rlib`, and so do the libraries of APKs. |
| Q866 | Collisions | Two dependencies whose names give the same identifier (`my-lib` and `my_lib`) are an error (`N0002`). |

## Alternatives considered

- **Keeping snake_case only**: package names would differ from the style most package managers
  use, and from Cargo, which the rest of Nova follows.
- **Importing with the hyphen** (`luna-engine::Engine`): `-` is the minus operator in a path.

## Consequences

- `nova new luna-engine` works, and the engine is imported as `luna_engine`.
- A package's name is no longer always its path root: tools that show one or the other must
  choose (the stable `TypeId` of ADR-0123 uses the identifier).
