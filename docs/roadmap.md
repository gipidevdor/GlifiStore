# Development roadmap

All phases are incremental engineering milestones. A phase closes only with linked
requirements, implementation, reproducible tests, retained evidence and residual-risk
review. Existing files do not establish completion.

The normative SQL target is [SQL:2023 with applicable published corrigenda](spec/sql-conformance.md).
Use the pinned official BNF XML as the syntax authority and track Core features,
optional parts, semantic rules and diagnostics separately. The existing EBNF
subset is a prototype. Deterministic generation, replay and bounded model checks
are acceptance work across the phases, not substitutes for conformance.

| Phase | Deliverables | Acceptance evidence |
| --- | --- | --- |
| 01 Foundation | SQL values, bounded memory, LE codecs, CRC32C, VFS, pager and buffer pool | Codec golden vectors, bounds/corruption tests, platform I/O matrix |
| 02 Storage | B+Tree, row records, primary indexes, allocation map | Split/merge/property tests, crash/reopen and corruption matrices |
| 03 SQL frontend | Official-grammar import, compiler, lexer/parser/AST, binder and catalog | Source/corrigendum mapping, grammar diagnostics, generated-artifact equivalence and reproducibility, negative SQL corpus |
| 04 Transactions | CRUD, WAL, recovery, checkpoint, ACID contract | Every commit boundary faulted, I/O failure outcomes, recovery invariants |
| 05 MVCC | Snapshot versions, concurrent writers, conflict checks and GC | Snapshot/anomaly tests, retained-version lifetimes, concurrency schedules |
| 06 Columns | Immutable segments, compression, statistics, vector scans | Scalar/vector equivalence, null/overflow tests and pruning correctness |
| 07 HTAP | Unified delta/column visibility and background consolidation | No duplicate/lost rows, pinned old snapshots, crash during consolidation |
| 08 Optimizer | Cost model, joins, aggregates, storage choice and parallelism | Result equivalence, plan regressions, bounded resource use |
| 09 Optimization | macOS-first profiling, cache locality, measured kernels and future SIMD dispatch | Native macOS measurements, reference/fallback equivalence, ISA matrices and fair external-engine comparisons |
| 10 Distribution | Stable C++ API, CLI, compatibility and platform packaging | Consumer builds, upgrade/reopen matrix and release gates |

The executable baseline integrates parts of Foundation, SQL and Transactions.
Table-level conflict detection, catalog metadata copying and snapshot serialization
still impose scaling limits. Paged SQL records, transactional indexes, record-level MVCC,
compression, a cost optimizer, query SIMD and AUTO policy remain open.

## Completed implementation steps

| Phase | Implemented scope | Next dependency |
| --- | --- | --- |
| 02 Storage | Canonical [slotted leaf pages](spec/models/index-leaf-page.md) with lookup, insertion, erasure, split and adjacent redistribution or merge | Record encoding and a tree update authority for parent changes and page retirement |
| 02 Storage | [Internal branch pages](spec/models/index-branch-page.md) with lower-fence routing, deterministic split promotion and bounded lookup from a root using one buffer pin | Transactional root publication with the existing WAL and SQL catalog |
| 02 Storage | [Row-record slots](spec/models/row-record-page.md) with borrowed access, stable identifiers and in-page compaction | SQL row encoding, overflow values and address lifetime through page retirement |
| 02 Storage | [Copy-on-write index insertion](spec/models/index-insert-planning.md) prepares recursive splits and root growth with caller-reserved pages | Transactional root publication, recursive deletion and version-aware range scans |
| 04 Transactions | [Same-extent v2 page batches](spec/models/same-extent-page-commit.md) reuse the existing WAL and support generation-checked index lookup | Page allocation and catalog root ownership in the SQL path |
| 03 SQL frontend | [Structural IR](spec/models/official-grammar-ir.md) import from the pinned SQL/Foundation grammar with provenance and byte-reproducible output | Semantic lowering, reviewed corrigendum mapping and generation equivalence |
| 06 Columns | Immutable [BIGINT bounds and null presence](spec/models/column-statistics-pruning.md) with conservative whole-base pruning on the borrowed SELECT path | Multi-segment pruning, compression and scalar/vector equivalence |
| 06 Columns | [Nullable BIGINT block codec](spec/models/bigint-column-block.md) with packed deltas, exact ranges and grouped seven-bit partial selection | Compressed SQL segment integration and engine-shaped measurements |
| 09 Optimization | [Fixed-width point batches](spec/models/fixed-width-point-batches.md), [ordered key validation](spec/models/catalog-ordered-bigint-keys.md), [indexed buffer metadata](spec/models/buffer-pool-index.md) and faster checked BIGINT block reads | Wider SQL admission, page-backed catalog ownership and compressed segment execution |
| 09 Optimization | [NEON quoted-token scanning, bound BIGINT SELECT filtering and portable contiguous COUNT](development/macos-optimization.md), with opt-in Metal filter, ordering and batched-count experiments | Typed vector inputs and engine-shaped measurements for analytical kernels |

Index and record pages compose with the independent Foundation pager. A
component fixture reopens both index and record images under one v2 commit.
The SQL engine still reads through the v2 catalog snapshot.
[Paged component verification](../engineering/evidence/paged-components-local-2026-11-29/README.md) The steps above leave the full
phase acceptance criteria and release gates open. [Native verification and measurements](../engineering/evidence/roadmap-index-grammar-columns-2026-11-29/README.md)

No Python/Rust/C bindings are planned in this C++23-only baseline. A later request
for additional language interfaces would need an explicit scope decision.

## Platform order and optimization admission

Prioritize functional correctness and measured optimization on macOS. Current
local execution evidence is macOS arm64. Keep the portable engine and one
persistence protocol behind the [platform boundary](spec/models/platform-boundary.md)
while the native implementations evolve. Linux, Windows and macOS x86_64 each
require a later native campaign; source/configuration availability is not a port
qualification. ARM64 is an instruction set, not an operating system.

Native builds are the current build contract. Cross-compilation remains rejected
until host grammar/audit bootstrap and target execution are modelled and verified.
Explicit SDK/architecture settings and universal compilation do not close those
execution or qualification obligations.

An optimized default must preserve reference results, NULL/overflow/error behavior
and the `.gsdb`/WAL representation, then show a measured benefit on the declared
macOS workload. Retain compiler/SDK/ISA, resource limits and raw samples. Do not
silently use a local CPU model, `-march=native` or fast-math. CRC32C compile-time
selection has local ARM64 equivalence and measurement evidence. Query SIMD
and runtime CPU feature dispatch remain planned.

## Capacity and performance baseline

The owner-selected minimum is the reference engine's default capacity profile, with
its configurable implementation ceilings tracked separately. The stretch direction
is five times each feasible capacity and five times measured performance on each
declared workload. Exact values, distinctions and unresolved representation limits
are normative in the [capacity baseline](spec/capacity-performance-targets.md) and
[ADR 0010](adr/0010-capacity-performance-target.md). These are acceptance
targets, not implemented or verified product claims.

The first focused capacity increment admits 10,000 columns, five times the
reference profile's default 2,000, under [ADR 0011](adr/0011-wide-column-capacity.md).
It does not remove the global cell, row, text or complete-catalog byte ceilings;
the reference profile's configurable 32,767-column ceiling remains a separate
target.

Progress beyond the current complete-catalog design requires the following order:

1. Integrate paged catalog/record ownership and indexes with the one transaction
   and WAL authority. SQL must access a working set without decoding the entire
   database; database size must become independent of process RAM.
2. Add overflow/chunked values and checked streaming reads/writes, with explicit
   value and row bounds, cancellation and transaction lifetime contracts.
3. Add bounded result iteration, external sorting/aggregation and spill ownership
   so query size is independent of an owning result vector's size.
4. Replace whole-catalog copying/validation/serialization with affected-record/page
   work while preserving statement atomicity, snapshot visibility and recovery.
5. Qualify progressively larger native workloads and failures. Use byte/offset
   boundary models and bounded synthetic fixtures; do not allocate theoretical
   reference maxima on a developer workstation.

## Performance experiments

Use the [paired comparison harness](development/reference-comparison.md) for an initial
paired baseline. The minimum performance target is parity and the stretch target
is a reference/GlifiStore time ratio of at least 5 on each declared comparable workload.
The initial two-workload harness does not cover indexes, joins, multi-client access
or all durability contracts. A result for one case cannot establish general parity.

Report compiler, build flags, CPU, memory limits, filesystem, dataset, SQL, indexes,
concurrency, isolation and synchronization policy. Keep memory and file modes and
instrumented and optimized builds separate. Retain raw samples and uncertainty.
Use DuckDB as an additional analytic reference when the analytic feature set exists.
Reject comparisons that trade durability, isolation or correctness for throughput.

## Format experiments

Compare 4, 8, 16 and 32 KiB pages across point reads, ingestion, scans, dirty working
sets and recovery. WAL integration into the main file is deferred until it offers a
measured benefit and a reviewed authority/recovery protocol. AUTO physical changes
remain deferred until manual layouts and snapshot-safe consolidation are stable.

## First complete milestone

The first complete functional milestone is the complete relational HTAP product on
macOS, as described in the target architecture. This baseline does not mark it complete.
Other OS/ISA native campaigns follow the macOS acceptance priority. Algorithm
choices must use explicit invariants, bounded resource/complexity analysis and
measured tradeoffs; a claim to use all newest techniques is not an acceptance test.
