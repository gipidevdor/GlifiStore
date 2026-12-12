# GlifiStore engineering guidance

GlifiStore is an architectural prototype of an embedded relational HTAP database.
The former key-value server and its evidence do not describe this implementation.

- Implement the database, build tools and native tests in C++23. CMake >= 3.25.
- Return `[[nodiscard]] Result<T>` / `std::expected` for recoverable operation failures.
  The [mandatory C++23 policy](docs/development/cpp23-policy.md) defines ownership,
  error, arithmetic and concurrency obligations and the scoped automated checks.
- Apply the [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines)
  to GlifiStore-owned C++. Use the adopted revision, rule mapping and documented
  interoperability decisions in the [C++23 policy](docs/development/cpp23-policy.md).
  Keep the lexical gate and formatter inventories aligned across owned code,
  tools, tests, examples, benchmarks, fuzz harnesses and Objective-C++ adapters.
  Review applicable rules on changed code and run `analyze` across the enabled targets.
  Document any necessary exception at its use site with its constraint and invariant.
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
- Refer to the external SQL reference engine generically in every owned file,
  filename, link, comment and generated status. Preserve the exact upstream
  provenance, raw technical evidence and identifiers required for interoperability.
  Run `cmake -P scripts/check-documentation.cmake`
  before handoff; publication runs the same check before generating the site.
- Follow `.clang-format`, using the version in `.clang-format-version`.
  The pinned native beautifier is mandatory for every owned C++ target and CI
  profile, including explicit target builds and `BUILD_TESTING=OFF`. Build and
  test gates check without rewriting sources; do not add a bypass option.
  Run `scripts/dev.sh format` and `scripts/dev.sh format-check` before handoff.
- A changed persistence, commit, snapshot or recovery contract requires an ADR and
  updated traceability. Do not transfer old GlifiStore assurance claims to the new DB.

## Algorithmic bounds and design review

- Define one logical operator before specializing its execution. State its
  identity, comparison or composition laws, NULL behavior, and observable
  order of work and failure. Require each physical strategy to preserve that
  contract against the ordinary implementation. Reuse typed binding,
  comparisons, folds, window accounting and private staging when the proof is
  shared. Use constrained callable strategies when the variable part is a
  reader, comparator or private action. Select them outside the hot loop
  when the admitted shape is constant. Check finite laws against the actual
  implementation where practical. Treat result order, logical work and
  first failure as separate proof obligations for an optimized strategy.
  Follow the [system composition model](docs/spec/models/system-algebra.md)
  and the component model at each boundary the change crosses.
- Choose the best defensible asymptotic class for the admitted operation and
  contract. Start with a lower bound from the information read and the result
  emitted. State time, auxiliary space, retained space, and I/O in terms of the
  dimensions that can grow independently, such as input bytes, rows, columns,
  matches, output rows, pages, snapshots and participants. Include preprocessing,
  ownership changes, amortized and worst-case costs, and the cost of a failed
  fast-path attempt followed by fallback. Document any higher class required by a
  verified ordering, failure, compatibility or resource constraint.
- Establish the worst-case bound on empty, maximum, fragmented, skewed and
  adversarially shaped inputs. Include nested traversals, key and text comparison
  costs, allocation growth, recursion, retries, contention and hash collisions.
  Treat average-case and amortized bounds as such. Set explicit work, storage,
  output and participant caps where the model needs them. Perform checked limit
  arithmetic and admission before expensive traversal, allocation or I/O, at the
  point compatible with the specified diagnostic order.
- Use a checked dense key span for direct indexing and a checked monotone key
  sequence for logarithmic bounds. Compute windows before materializing rows if
  all skipped evaluations and work outcomes can be accounted for. Charge the
  logical work of the reference path exactly where it governs acceptance. Qualify
  any dependence on a library's actual comparison count and retain the ordinary
  route on other libraries. Treat a short sorted window as lookup plus output,
  and distinguish that cost from cold open, setup and index maintenance.
- Reuse parsing only by exact admitted input bytes. Bound the cache and borrow
  its immutable result through an owner that outlives each use. Bind each call
  against its own parameters and live catalog. Validate metadata on its actual
  owner and generation before skipping work. Preserve ordered prefix and first
  error behavior on rejected speculative batches.

## Secure and safe by design

- Identify input authority, protected assets and effective enforcement at every
  public, file, tooling and publication boundary. Treat SQL, bound values,
  catalog and WAL bytes, grammar and workflow inputs as untrusted in their
  applicable threat models. Validate shape, ownership and bounds before using
  derived addresses, allocating work or mutating state. Follow [SECURITY.md](SECURITY.md)
  and the applicable operational models.
- Separate admission, preparation and publication. Use least authority, explicit
  owners, checked transitions and a recoverable failure outcome at each boundary.
  Establish lifetime, ordering, arithmetic and resource bounds before exposing
  state. Preserve the difference between rejection, rollback and an indeterminate
  I/O result. Keep retries, cancellation and cleanup bounded by the contract.
- Check the first failure and the resulting state as well as successful outputs.
  Exercise overflow and limit boundaries, malformed input, partial progress,
  competing errors, stale snapshots and concurrent schedules that can affect the
  change. Retain the relevant oracle, native evidence and residual risks.

## Performance and equivalence

- When a change reaches a protected workload, qualify the candidate against
  the pinned [native performance invariants](docs/spec/models/native-performance-invariants.md).
  Keep the admitted inputs, reference revision, measured boundary and tolerance
  fixed during qualification. Use exact result and first-error oracles for the
  logical contract and record native latency and residency separately.
- Aim to outperform the external SQL reference engine on equivalent, supported
  workloads. Compare latency, throughput, scaling, peak RSS, reopen, rollback and
  durable I/O separately. Match inputs, results, preparation boundaries and
  durability settings and record the workload sizes and remaining gaps.
- Use Apple ARM64 intrinsics for measured CPU kernels and consider Metal for
  large, independent batches with reusable buffers and bounded output. Measure
  Metal setup, packing, submission, synchronization and readback end to end.
  Keep dispatch and hardware code under `src/platform/`, retain the CPU
  reference path, and enable acceleration by default only after native
  equivalence and performance checks across the admitted range.

- Start with the workload, the reachable paths and the cost to remove. Prefer
  eliminating scans, copies, allocations, lookups or I/O to scheduling the
  same work on more threads. Review ordinary paths, accelerated paths, small
  inputs, empty inputs, mixed layouts and fallbacks. Remove unreachable code
  after checking runtime dispatch, callers, build profiles and tests.
- Reuse a result when its checked input and owning generation are unchanged.
  Fuse repeated traversals when their effects and first-error order permit it.
  Document the separate obligation served by a retained second pass.
- Bind and validate once when the checked result can be reused. Borrow token
  text and typed cells for synchronous reads. Resolve direct column ordinals
  before traversal. Use schema, index, range or NULL facts to skip proven work.
  Keep SQL work charges, encounter order, pagination, output ownership and
  checked diagnostic precedence, including on early rejection. See
  [borrowed SELECT input](docs/spec/models/borrowed-select-input.md) and
  [parser token text](docs/spec/models/parser-token-text.md).
- Keep numerical results invariant across schedules and backends. Integer
  reductions need a proof for intermediate overflow and first-error order.
  Approximate reductions keep their evaluation order unless a different
  numerical contract is explicitly required and verified. Keep DECIMAL and
  temporal coordinates in checked integer arithmetic. Preserve exact casts,
  declared precision, canonical comparisons and normalized key identities.
- Use bounded batches for independent work on immutable input and disjoint
  output. Select ranges and admission thresholds from the work size, cost
  and participant bound. Keep established fast paths enabled by default
  for eligible shapes. Preserve scalar handling for short or unsupported
  shapes, cancellation before each invocation, and worker acknowledgement
  before releasing borrowed state. Check result and error ordering separately
  from callback scheduling. See [parallel admission](docs/spec/models/default-parallel-admission.md)
  and [worker and batch ownership](docs/spec/models/engine-concurrency.md).
- Keep catalog generations compact. Share immutable schema and untouched
  row-directory sections, visibility metadata and blocks. Detach only
  modified sections and bound temporary structures to the admitted work.
  Stage and verify dense fixed-width batches before publishing them. Measure
  peak memory and crossed block boundaries, including with an older snapshot
  pinned. See [delta row directory](docs/spec/models/delta-row-directory.md),
  [shared table columns](docs/spec/models/shared-table-columns.md) and
  [transaction append](docs/spec/models/transaction-append.md).
- Use compact typed representations and checked shape-specific codecs.
  Exploit ordered prefixes without materializing hash nodes when comparison
  proves uniqueness. Replay into the ordinary membership check on inversion.
  Fuse byte passes and use bounded word or SIMD kernels when the format and
  measured workload permit. Check unaligned input, partial tails, signed and
  nullable domains, malformed bytes and the first failing cell against the
  reference path. Preserve canonical bytes and WAL and publication order.
- Qualify accelerated defaults with paired native Release observations
  against the actual prior source, exact oracles and controls for setup,
  small inputs and fallback. Separate kernel, end-to-end, peak-memory and
  durability measurements. Preserve reproducible commands, source digests
  and accepted raw results. Keep performance claims limited to the measured
  workloads. Run the integrated correctness and race profiles for the
  changed paths before handoff.

## Source license headers

- Start every GlifiStore-owned code file with the following SPDX notices in the
  language's comment syntax. Use the applicable copyright year or year range.

  ```text
  SPDX-FileCopyrightText: 2026 GlifiStore contributors
  SPDX-License-Identifier: BSD-3-Clause
  ```

- Apply the notices to native sources and headers, tests, benchmarks, examples,
  build and workflow code, scripts, authored grammar and SQL, and website source.
  Keep any required opening directive first, such as a shebang, HTML doctype or
  CSS charset declaration. Emit the notices from the generator for generated
  GlifiStore-owned code.
- Preserve existing upstream notices and the exact contents of vendored sources,
  upstream-derived fixtures and retained evidence. Add notices to new owned
  probes before recording their evidence.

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
