# GlifiStore engineering guidance

GlifiStore is an architectural prototype of an embedded relational HTAP database.
The former key-value server and its evidence do not describe this implementation.

- Implement the database, build tools and native tests in C++23. CMake >= 3.25.
- Return `[[nodiscard]] Result<T>` / `std::expected` for recoverable operation failures.
  The [mandatory C++23 policy](docs/development/cpp23-policy.md) defines ownership,
  error, arithmetic and concurrency obligations and the scoped automated checks.
- Keep one catalog, one transactional authority and one persistence format.
- Prioritize measured macOS optimization while keeping SQL, transactions and `.gsdb`
  codecs portable. Isolate production OS/ISA dependencies under `src/platform/` and follow
  `docs/adr/0007-macos-first-platform-boundary.md`. Target admission is not qualification;
  OS and ISA are separate axes. Native builds are currently required. Do not introduce
  automatic `-march=native`, a fixed Apple CPU, fast-math or a platform-specific format.
  An accelerated default requires reference equivalence and retained native measurements.
- Before implementing a new component or behavioural change, define and review its
  states, modes, guarded transitions, invariants, outcomes and refinement obligations
  under `docs/spec/models/`. Follow `docs/spec/operational-model-v1.md` and ADR 0004.
  Existing descriptive models and passing tests are not formal correctness proofs.
- Follow the SQL:2023 baseline and published corrigenda selected in ADR 0002.
  Use the pinned official BNF XML under `grammar/iso/`; grammar provenance alone
  does not establish parser equivalence or SQL conformance. See `docs/spec/sql-conformance.md`.
- Use explicit little-endian codecs and checked size/offset arithmetic. Never persist
  the memory layout of C++ objects. Prefer RAII and explicit ownership.
- Constrain C++23 generic APIs, borrow for reads and move explicit owners. For concurrency,
  document lifetime, ordering, bounds and failure contracts; verify native atomic progress
  separately from whole-operation claims. Follow `docs/spec/concurrency-v1.md` and ADR 0003.
- Keep changes traceable to requirements, specifications, tests, evidence and residual
  risks under `engineering/` and `docs/`. Follow `docs/assurance.md`.
- The assurance process is inspired by DO-178C; it does not confer certification.
  DAL, independent verification, tool qualification, structural coverage and platform
  durability qualification remain unassigned or open until supported by evidence.
- Do not describe performance targets, planned SQL, indexes, SIMD, AUTO placement,
  background consolidation or durability as implemented merely because documented.
- Follow `.clang-format`, using the version in `.clang-format-version`.
  Run `scripts/dev.sh format` and `scripts/dev.sh format-check` before handoff.
- A changed persistence, commit, snapshot or recovery contract requires an ADR and
  updated traceability. Do not transfer old GlifiStore assurance claims to the new DB.

## End-of-task cleanup

When finishing a task, remove temporary files, redundant downloads, and regenerable
build or test artifacts that are no longer needed. Keep deliverables, useful
verification evidence, active toolchains and dependencies, and user files. Report
material space savings when measured. Reuse a build tree; bound test database sizes.
