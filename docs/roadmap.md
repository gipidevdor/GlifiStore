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
| 09 Optimization | macOS-first profiling, cache locality, measured kernels and future SIMD dispatch | Native macOS measurements, reference/fallback equivalence, ISA matrices and fair SQLite/DuckDB comparisons |
| 10 Distribution | Stable C++ API, CLI, compatibility and platform packaging | Consumer builds, upgrade/reopen matrix and release gates |

The executable baseline crosses parts of Foundation, SQL and Transactions to test
integration early. It does not close those phases. Whole-catalog copying/conflict
detection and snapshot serialization are temporary implementations with explicit
scaling limits. The pager, B+Tree, record-level MVCC, compression, cost optimizer,
SIMD and AUTO policy remain separate work.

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
silently use a local CPU model, `-march=native` or fast-math. Hardware-accelerated CRC, SIMD
and runtime CPU feature dispatch remain planned; the platform extraction supplies
neither those kernels nor a speedup claim.

## Performance experiments

The initial ratios to SQLite are hypotheses: key lookup 2x, batch insert 4x,
concurrent writes 5x, full scan 10x, numeric aggregate 15x, selected analytic queries
20x. Use DuckDB as an additional analytic reference. Report compiler, build flags,
CPU, memory limits, filesystem, dataset, SQL, indexes, concurrency, isolation and
synchronization policy. Retain raw samples and uncertainty. Reject comparisons
that trade durability or isolation for a favorable throughput figure.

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
