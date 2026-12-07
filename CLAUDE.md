# Sagitario

Compiled systems language (Rust-like safety, TS/Java/C#-style classes, JS-style functional
features), compiled to C11, and moving to LLVM IR (`docs/roadmap-v3.md`). The compiler is written
in Sagitario (`compiler/`) and builds from a seed of the C it generates for itself (`bootstrap/`).

@CONTRIBUTING.md

## Sources of truth
- Language semantics/syntax: `docs/spec/` (normative). Rationale: `docs/adr/`.
- Compiler structure: `docs/architecture.md`. Test harness: `docs/testing.md`.
- Scope and milestones: `docs/roadmap.md`, then `docs/roadmap-v2.md` and `docs/roadmap-v3.md`
  (the LLVM backend). F0–F6 are done; do not implement F7+ features
  (installers, `nova update self`, `async`/`await`, ...) unless asked.

## Rules
- Languages: talk with the user in Spanish, every message, including the short ones between
  tool calls; write everything in the repository in English (code, comments, diagnostics,
  docs, ADRs, commit messages).
- Never invent syntax or semantics. If the spec is silent or ambiguous (see its open
  questions), stop and ask. Changing a decision requires a new ADR that supersedes the old
  one, plus a spec update.
- The compiler, Nova and the runtime have zero external dependencies, except LLVM for the
  compiler (docs/adr/0130-an-llvm-backend.md). Ask before adding any other dependency anywhere.
- The compiler must never panic on user input: every failure is a diagnostic with a code
  (`E0001`…), a span and a message. Any internal compiler error gets a regression test in the
  harness.
- Generated C is strict C11: no compiler extensions, no undefined behavior (signed overflow
  goes through runtime helpers).
- The compiler, Nova and the harness build without warnings (the bootstrap scripts enforce
  it). Update the seed (`--update-seed`) only when the compiler needs something the seed cannot
  compile, or when the driver it carries must change.
- Do not loosen checks (warnings, sanitizers, expected dumps, skipped tests) to make code pass.
- Keep the VS Code extension in step with the language. A change that adds syntax, a keyword, a
  token, an attribute or a standard-library API also updates, in the same change, what the
  editor offers for it: the grammar (`editors/vscode/syntaxes/`), the snippets
  (`editors/vscode/snippets/`), the completion and semantic tokens of `sag lsp`
  (`compiler/src/lsp/completion.sag`, `tokens.sag`), their sessions in `tests/lsp/`, and the
  feature list of `editors/vscode/README.md`. `sag run tools/vscode.sag` installs the result in
  the local VS Code.
