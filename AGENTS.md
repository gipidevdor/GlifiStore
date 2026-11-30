# GlifiStore engineering guidance

GlifiStore is an architectural prototype of an embedded relational HTAP database.
The former key-value server and its evidence do not describe this implementation.

- Implement the database, build tools and native tests in C++23. CMake >= 3.25.
- Return `[[nodiscard]] Result<T>` / `std::expected` for recoverable operation failures.
  The [mandatory C++23 policy](docs/development/cpp23-policy.md) defines ownership,
  error, arithmetic and concurrency obligations and the scoped automated checks.
- Keep one catalog, one transactional authority and one persistence format.
- Build GlifiStore as an Apple-only C++23 product, with native macOS as the currently
  admitted OS. Follow `docs/adr/0029-apple-only-product.md`; non-Apple ports are outside
  product scope. Preserve common SQL, transaction and checked `.gsdb` semantics while
  isolating Darwin/ISA dependencies under `src/platform/`. Target admission is not qualification;
  OS and ISA are separate axes. Native builds are currently required. Do not introduce
  automatic `-march=native`, a fixed Apple CPU, fast-math or a platform-specific format.
  An accelerated default requires reference equivalence and retained native measurements.
  Vectorize eligible loops whenever the operation contract and native evidence permit.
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
- Describe the external SQL reference engine generically in all owned documentation,
  documentation filenames, links and generated status. Preserve original raw technical
  evidence and upstream provenance. Run `cmake -P scripts/check-documentation.cmake`
  before handoff; publication runs the same check before generating the site.
- Follow `.clang-format`, using the version in `.clang-format-version`.
  The pinned native beautifier is mandatory for every owned C++ target and CI
  profile, including explicit target builds and `BUILD_TESTING=OFF`. Build and
  test gates check without rewriting sources; do not add a bypass option.
  Run `scripts/dev.sh format` and `scripts/dev.sh format-check` before handoff.
- A changed persistence, commit, snapshot or recovery contract requires an ADR and
  updated traceability. Do not transfer old GlifiStore assurance claims to the new DB.

## End-of-task cleanup

When finishing a task, remove temporary files, redundant downloads, and regenerable
build/test artifacts and task caches that are no longer needed. Reuse a build tree;
bound test database sizes. Remove scratch databases, executable test output,
profiling data, bytecode caches and completed temporary worktrees after retaining
the required evidence. Do not remove native test/benchmark source, user files,
active workspaces or the toolchains/dependencies still used by the project.

Retain at most the two newest accepted benchmark campaigns in the current checkout,
globally across benchmark tools. The retained campaigns are listed in
`engineering/benchmark-retention.json`. Keep only final accepted observations for
each retained campaign; remove superseded/preintegration copies. When adding a new
campaign, prune the oldest raw results and associated redundant benchmark artifacts,
update the registry and affected checksums, and replace historical result links
with immutable Git links. Preserve non-benchmark correctness/failure evidence and
never present pruned results as a newly verified claim. Historical Git revisions
provide the archive; do not accumulate extra benchmark archives in the checkout.

Perform this cleanup before every handoff and report measured material space savings.
