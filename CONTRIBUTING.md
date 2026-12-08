# Contributing to Sagitario

## Requirements

- clang, the one C compiler supported, as CI tests each platform once with it
  ([ADR-0130](docs/adr/0130-an-llvm-backend.md), Q902). On Windows: official LLVM
  (`x86_64-pc-windows-msvc`) plus Visual Studio Build Tools, for its linker and C library. If
  `clang` on your `PATH` is an MSYS2/MinGW clang, set `SAG_CC` to the LLVM one.
- A 64-bit system: the seed of the compiler does not build on 32-bit hosts.
- `curl` and `tar`, with which the bootstrap downloads LLVM 23 for the compiler: the archive that
  `tools/llvm.lock` names for your host ([ADR-0131](docs/adr/0131-llvm-in-the-toolchain.md)). Without
  one, it builds LLVM from the submodule `llvm-project` (`git submodule update --init --depth 1
  llvm-project`), which needs CMake, Ninja, Python 3 and a C++ compiler.
- Optionally, the Android NDK (`ANDROID_NDK_HOME`) for the cross-compilation tests, and Node.js
  for the VS Code extension.

## Commands

```sh
sh bootstrap/build.sh           # build/bin/sag and build/bin/nova from the seed, linking LLVM
bootstrap/build.ps1             # the same on Windows (PowerShell)
sh bootstrap/build.sh --install # also copy them to ~/.sagitario/bin and add it to PATH
sh bootstrap/build.sh --debug   # the compiler in debug: an integer overflow in it panics
sh bootstrap/build.sh --update-seed   # write the seed of every host and the runtime's header to bootstrap/
sh bootstrap/build.sh --dist          # also write the archive of a release to build/dist/
SAG_CC=clang-23 sh bootstrap/build.sh # choose the clang
sh bootstrap/build.sh --build-llvm   # build LLVM from the submodule into build/llvm/ (about an hour)
SAG_LLVM=/path/to/llvm-config sh bootstrap/build.sh   # link another LLVM 23
sag run tools/llvm.sag          # generate compiler/src/llvm/c_api.sag again, when LLVM moves
sag version --verbose           # the versions of sag and of the LLVM linked into it

sag build main.sag              # compile
sag run main.sag -- a b         # compile and run, forwarding arguments
sag check main.sag              # front end only
sag check --dump=types main.sag # the result of a pass: tokens, ast, resolve, declarations, types, c
sag build main.sag --emit-c     # also write the generated C
sag run --release main.sag      # optimized; integer overflow wraps
sag run --sanitize main.sag     # with ASan and UBSan (the test harness always uses it)
sag run --sanitize=thread main.sag   # with TSan instead, on Linux and macOS
SAG_CC=clang-23 sag build main.sag   # choose the clang (or --cc)
sag fmt                         # format the .sag files below `.`, as rustfmt (docs/fmt.md)
sag fmt --check compiler        # report what is not formatted, without writing

sag run tests/harness/main.sag -- --sag build/bin/sag --nova build/bin/nova   # every test (docs/testing.md)
sag run tests/harness/main.sag -- --sag build/bin/sag suites lsp             # some groups
SAG_BLESS=1 sag run tests/harness/main.sag -- --sag build/bin/sag dumps lsp  # rewrite expected files
SAG_TEST_SANITIZE=0 sag run tests/harness/main.sag -- --sag build/bin/sag   # faster, without sanitizers
ANDROID_NDK_HOME=/path/to/ndk sag run tests/harness/main.sag -- --sag build/bin/sag   # also Android

nova new demo                   # a package (docs/nova.md); then, inside it:
nova run -- a b                 # build target/debug/demo and run it
nova check                      # front end only
nova bindgen lib.h --output src/lib.sag   # Sagitario declarations of a C header (docs/nova.md)

cd editors/vscode && npm ci && npm run package   # the VS Code extension: sagitario.vsix
code --install-extension editors/vscode/sagitario.vsix   # it starts `sag lsp` from PATH
sag run tools/vscode.sag        # both, replacing the extension installed in your VS Code
```

On Windows, `build/bin/sag.exe` and `build/bin/nova.exe`.

The compiler, Nova and the harness must build without warnings: the bootstrap scripts fail if
`sag check` reports anything for them.

## Releasing

The version of Sagitario is in `compiler/src/version.sag`, `compiler/Nova.toml`,
`editors/vscode/package.json` and `editors/vscode/package-lock.json`, which must agree (the harness
checks it), and the sessions in `tests/lsp/` expect it. One command changes all of them:

```sh
sag run tools/version.sag -- 0.11.0   # without a version, it prints the current one
```

Move the entries under `[Unreleased]` in `CHANGELOG.md` to a section for the new version, with
its date and link. Then rebuild `sag`, run the harness, commit, and push the tag:

```sh
git tag v0.11.0 && git push origin v0.11.0
```

Pushing a tag `vX.Y.Z` with that version to GitHub runs `.github/workflows/release.yml`,
which builds the archive of each platform, runs the harness with it, and publishes them with their
checksums, the installers in `install/` and the VS Code extension as a GitHub Release
(docs/adr/0068-releases-and-distribution.md, docs/adr/0069-installers.md,
docs/adr/0071-vscode-extension-with-the-releases.md). To try the installers on a local archive:

```sh
sh bootstrap/build.sh --dist && (cd build/dist && sha256sum sagitario-*.tar.gz > SHA256SUMS)
sh install/install.sh --from "file://$PWD/build/dist" --dir /tmp/sagitario --no-modify-path
```

## Documentation map

- Language rules: [`docs/spec/`](docs/spec/README.md). Decisions and their rationale:
  [`docs/adr/`](docs/adr/README.md).
- Compiler structure: [`docs/architecture.md`](docs/architecture.md).
- Test harness: [`docs/testing.md`](docs/testing.md).
- Package manager: [`docs/nova.md`](docs/nova.md).
- Formatter and `sagitariofmt.toml`: [`docs/fmt.md`](docs/fmt.md).
- Benchmarks against other languages: [`benchmarks/`](benchmarks/README.md), with the results in
  [`docs/benchmarks.md`](docs/benchmarks.md).
- Phases and acceptance criteria: [`docs/roadmap.md`](docs/roadmap.md).

## Definition of Done (every language feature)

1. The spec section is updated.
2. A `run-pass` test exists, plus one `compile-fail` test per rule that can be violated.
3. New diagnostics have a registered code, a clear message and a `compile-fail` case (enforced
   by the test suite); add labels or `help` when they point to the fix.
4. The bootstrap (`bootstrap/build.sh` or `build.ps1`) and the harness pass on all CI platforms.

## Changing the language

Do not change syntax or semantics in code alone. Write a new ADR (superseding the old one if
needed), update the spec, then implement.

## Conventions

- Everything in English: code, comments, diagnostics, commit messages, documentation.
- [Conventional Commits](https://www.conventionalcommits.org/) with the part of the compiler as
  scope, e.g. `feat(parser): parse match expressions`, `fix(types): reject implicit i32 to i64`.
  Use `docs`, `ci`, `runtime`, `nova`, `lsp` or `harness` as scope for other changes.
- Branches `feat/...` and `fix/...`; pull requests into `main`; CI must be green to merge.

## License

Licensed under either of [MIT](LICENSE-MIT) or [Apache-2.0](LICENSE-APACHE), at your option.
Unless you state otherwise, any contribution you submit is dual-licensed the same way.
