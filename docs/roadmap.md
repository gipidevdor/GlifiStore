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
| 09 Optimization | Apple-native profiling, cache locality, measured kernels and future SIMD dispatch | Native macOS measurements, reference/fallback equivalence, ISA matrices and fair external-engine comparisons |
| 10 Distribution | Stable C++ API, CLI, compatibility and Apple packaging | Consumer builds, upgrade/reopen matrix and release gates |

The executable baseline integrates parts of Foundation, SQL and Transactions.
Table-level conflict detection, catalog metadata copying and snapshot serialization
still impose scaling limits. It includes a bounded opt-in paged row path. General
paged ownership, transactional indexes, record-level MVCC, compression, a cost
optimizer, query SIMD and AUTO policy remain open.

## Completed implementation steps

| Phase | Implemented scope | Next dependency |
| --- | --- | --- |
| 02 Storage | Canonical [slotted leaf pages](spec/models/index-leaf-page.md) with lookup, insertion, erasure, split and adjacent redistribution or merge | Record encoding and a tree update authority for parent changes and page retirement |
| 02 Storage | [Internal branch pages](spec/models/index-branch-page.md) with lower-fence routing, deterministic split promotion and bounded lookup from a root using one buffer pin | Transactional root publication with the existing WAL and SQL catalog |
| 02 Storage | [Row-record slots](spec/models/row-record-page.md) with stable identifiers and [canonical typed SQL values](spec/models/typed-row-record.md) | Overflow values and address lifetime through page retirement |
| 02 Storage | [Copy-on-write index insertion](spec/models/index-insert-planning.md) prepares recursive splits and root growth from Foundation or one v2 generation | Transactional root publication, recursive deletion and version-aware range scans |
| 04 Transactions | [Same-extent v2 page batches](spec/models/same-extent-page-commit.md) reuse the existing WAL and support generation-checked index lookup | Page allocation and catalog root ownership in the SQL path |
| 04 Transactions | [Typed BIGINT point rows](spec/models/paged-bigint-rows.md) compose an index path and a record page under one existing v2 commit | Durable catalog root placement and SQL snapshot routing |
| 04 Transactions | The opt-in [paged catalog](spec/models/durable-paged-catalog.md) persists a bounded BIGINT root and serves current-snapshot point SELECT | Generalized paged tables and lazy reopen |
| 04 Transactions | [Multiple record pages and sparse commits](spec/models/multipage-paged-commits.md) preserve one WAL and a single index leaf, and stage full images only for metadata and affected record pages on eligible edits | Multi-level index roots, page reuse and sparse insert, delete and variable-size mutations |
| 03 SQL frontend | [Structural IR](spec/models/official-grammar-ir.md) import from the pinned SQL/Foundation grammar with provenance and byte-reproducible output | Semantic lowering, reviewed corrigendum mapping and generation equivalence |
| 06 Columns | Immutable [BIGINT bounds and null presence](spec/models/column-statistics-pruning.md) with conservative whole-base pruning on the borrowed SELECT path | Multi-segment pruning, compression and scalar/vector equivalence |
| 06 Columns | [Nullable BIGINT block codec](spec/models/bigint-column-block.md) with packed deltas, exact ranges and grouped seven-bit partial selection | Compressed SQL segment integration and engine-shaped measurements |
| 09 Optimization | [Fixed-width point batches](spec/models/fixed-width-point-batches.md), [ordered key validation](spec/models/catalog-ordered-bigint-keys.md), [indexed buffer metadata](spec/models/buffer-pool-index.md) and faster checked BIGINT block reads | Wider SQL admission, page-backed catalog ownership and compressed segment execution |
| 09 Optimization | [NEON quoted-token scanning, bound BIGINT SELECT filtering and portable contiguous COUNT](development/macos-optimization.md), with opt-in Metal filter, ordering and batched-count experiments | Typed vector inputs and engine-shaped measurements for analytical kernels |
| 09 Optimization | [Compact BIGINT ordering windows](spec/models/compact-bigint-order-window.md) defer owning projection until after sorting and preserve checked comparison work | Bounded selection with a checked work contract for additional query shapes |
| 09 Optimization | [Bound TEXT scans](spec/models/sql-like.md) reuse eligible LIKE pattern preparation and direct TEXT predicate binding | Additional shapes, typed vector inputs and measured column execution |
| 09 Optimization | [Ordinary file point preparation](spec/models/catalog-size-reuse.md) stages non-key replacement cells through the checked BIGINT key and canonical extent witnesses. [Aligned decode](spec/models/catalog-codec-bounds.md) attaches private blocks directly | Variable-size paged updates and lazy snapshot open |

The opt-in path persists up to eight record pages for one ROW table and can
route point SELECT through the current root. A sparse replacement stages the
metadata and changed record pages while retaining the leaf. The final gates below
introduce the v3 working-set owner before generalizing paged SQL mutations.
[Native multi-page verification](../engineering/evidence/multipage-paged-commits-local-2026-11-30/README.md)

No Python/Rust/C bindings are planned in this C++23-only baseline. A later request
for additional language interfaces would need an explicit scope decision.

## Apple-only product and optimization admission

Build an Apple-only product, with native macOS as the admitted OS under
[ADR 0029](adr/0029-apple-only-product.md). Non-Apple ports are outside scope.
Current local execution evidence is macOS arm64; Intel macOS requires a separate
native campaign. Keep one C++23 semantic contract and persistence protocol behind
the [Darwin boundary](spec/models/platform-boundary.md). Other Apple OS families,
simulators and Catalyst require SDK, storage and lifecycle admission before support
is claimed. ARM64 is an instruction set, not an operating system.

Native builds remain the current build contract. Cross-compilation and XCFramework
production require reviewed host grammar/audit bootstrap and target execution.
Explicit SDK/architecture settings and universal compilation do not close those
execution or qualification obligations. See the separate
[Swift integration proposal](#swift-and-apple-distribution).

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

### Final integration gates

[ADR 0024](adr/0024-final-paged-htap.md) fixes the final architecture. Each gate
refines that design and needs implementation, native verification and retained
evidence before promotion. The v2 experiments remain the executable baseline
until cutover.

The internal [v3 storage foundation](spec/models/v3-file-foundation.md) now
admits append-only commits and can reopen or replay them without loading the
transitive page graph. Durable allocation and retirement enter at the paged
ownership gate.

[ADR 0030](adr/0030-v3-typed-pages-and-offline-publication.md) adds checked
catalog names, schemas, table descriptors, typed rows, overflow and ordered
keys, bounded page pins and epochs, allocation leaves and private reclamation
plans. [ADR 0031](adr/0031-verify-and-install-v3-import.md) connects private
source recovery to staged conversion, catalog-wide typed comparison and atomic
installation. Schema and text overflow preserve the full admitted name and key
extents. [ADR 0032](adr/0032-v3-durable-reserve-credits.md) admits noncontiguous
reuse of durable reserved addresses through the existing WAL. The
[catalog row revision planner](spec/models/paged-catalog-row-revision.md)
composes a checked replacement row directory with a fresh descriptor and name
path. It preserves the previous root and schema-backed names through
publication and reopen. The live cutover gate still requires SQL mutation
integration and reclaiming retired content under its reader and recovery
horizons.

| Gate | Implementation order | Required witnesses |
| --- | --- | --- |
| V3 storage | Explicit superblock, page and WAL codecs, bounded replay, root-only open and checked page fault-in | Golden bytes and offset tests, exact old/target replay at each barrier, failed pre-arm preservation, bounded replay memory and lazy detection of damaged pages |
| Paged ownership | Immutable root acquisition, allocator and retirement ledger, bounded clean-page cache and private write plans | Begin/publish/reuse schedules, old incarnations rejected after reuse, retired pages kept while pinned, pinned-cache and disk/quota rejection, bounded allocator closure |
| ROW and cutover | Paged SQL catalog and indexed CRUD, variable-size and overflow records, multi-level point/range indexes, explicit v2 importer and live v3 admission | Exact typed equality with ordinary and paged v2 sources, ordered range oracle and split/merge, pinned and private visibility, atomic import/no-clobber failure, files larger than the declared RAM budget |
| HTAP and execution | Pull-based typed batches, bounded spills and result ownership, durable column segments and atomic hybrid consolidation | SQL values, ordering and errors against the scalar oracle, above-budget spill and cancellation cases, exactly one visible copy through update/delete/consolidation, old snapshots and WAL cuts |
| Native acceptance | Add reviewed conflict refinements, measured CPU and GPU operator choices, capacity and release qualification | Native target and filesystem matrix, backend value/error parity, paired end-to-end comparisons and retained resource bounds for every declared workload |

## Apple-native HTAP design proposals

**Status [P]**. Target an embedded C++23 engine for Apple applications that
combine low-latency transactions, large local analytical queries and on-device
search in one database. Prioritize native macOS on Apple silicon under
[ADR 0029](adr/0029-apple-only-product.md). Preserve the shared catalog, commit
authority and `.gsdb`/WAL protocol defined in the
[paged HTAP integration contract](spec/final-htap-integration.md). Before
implementation, document and review each proposal's detailed model under the
[operational-model process](spec/operational-model-v1.md) and link its requirements
to the planned acceptance evidence. Changes to persistence, snapshot, commit or
recovery contracts require an ADR.

### Apple Silicon query acceleration

Build on [existing native kernels and opt-in Metal experiments](development/macos-optimization.md).
Design cost-based placement over bounded typed batches. Evaluate ARM NEON for
vector filters, Accelerate for eligible numeric operators and Metal for large
column scans, aggregations and joins. Evaluate shared CPU/GPU buffers on unified
memory, including the cases where layout conversion or staging still copies data.
Require scalar CPU fallback and equivalence for SQL results, NULLs, ordering and
errors. Measure first use and steady state end to end on declared hardware and
datasets, including million-row queries, setup, packing, synchronization and peak
memory, before selecting an accelerated default.

### Swift and Apple distribution

Design a first-party XCFramework and idiomatic Swift facade over the C++23 engine
for self-contained application distribution using Apple system frameworks.
Evaluate `async`/`await`, actor isolation and a SwiftData-style `@Table` macro.
Specify transaction confinement, cancellation and Swift error mapping against
the [native client contract](spec/client-semantics-v1.md). Evaluate copy-free
`Data` and `Span` access where ownership, immutability and lifetime permit it.
Validate with native macOS consumer builds and concurrent use. iOS slices
require separate SDK, host-tool, storage and lifecycle admission under ADR 0029.

### Historical SQL and retained snapshots

Design durable version retention over paged MVCC so system-versioned tables can
support `SELECT * FROM readings FOR SYSTEM_TIME AS OF <point in time>` under the
[SQL:2023 baseline](spec/sql-conformance.md). Define how a query time maps to a
committed view of data and schema, how retention and storage quotas interact with
active snapshot pins, and what an expired query returns. Evaluate APFS `clonefile`
as an optional copy-on-write optimization for physical snapshot copies and measure
its storage and latency costs. Require isolation and recovery evidence across
consolidation, reclamation and reopen. Historical reads can support audits,
reproducible debugging and application-level undo/redo.

### Integrated vector and full-text search

Design a native `VECTOR` type with explicit dimensions and distance semantics, and
integrated full-text search with defined tokenization and ranking. Start with an
exact vector search reference and evaluate HNSW and IVF for approximate search,
with candidate distance kernels in Accelerate (vDSP or BNNS) or Metal. Design
index updates, visibility and recovery within the common commit protocol. Measure
recall against exact search alongside latency and resource use, and verify
snapshot-consistent results through updates, deletes and reopen. Target local
semantic search and retrieval-augmented generation within the application bundle.

### Rich SQL values and borrowed binary data

Extend the [initial scalar subset](spec/client-semantics-v1.md#sql-subset) with
complete semantics for `DOUBLE PRECISION` and UTF-8 text with versioned collations,
and design `TIMESTAMP WITH TIME ZONE`, binary JSON (a proposed `JSONB` form) and
large `BLOB` values. Specify numeric edge cases, time and offset semantics, SQL
extension boundaries and checked inline and overflow encodings. Evaluate `mmap`
and immutable, snapshot-owned BLOB and binary JSON views where byte lifetimes
permit borrowing. Verify bounds, corruption handling, round trips, comparison
and index consistency, and borrow lifetimes across reclamation.

### Adaptive consolidation and query telemetry

Preserve manual consolidation and design an opt-in adaptive background mode for
hybrid tables. Evaluate delta size and age as triggers under explicit budgets,
with backpressure and macOS utility QoS (`QOS_CLASS_UTILITY`). Govern cancellation
and retries by the same snapshot-safe consolidation and WAL publication contract.
Design `EXPLAIN ANALYZE` counters that distinguish rows and bytes read from the
recent row delta and consolidated columns, alongside operator timing. Verify
counter accuracy and overhead, visibility and recovery across consolidation,
and foreground latency and jitter under contention for audio and graphics workloads.

## Performance experiments

Use the [paired comparison harness](development/reference-comparison.md) for an initial
paired baseline. The minimum performance target is parity and the stretch target
is a reference/GlifiStore time ratio of at least 5 on each declared comparable workload.
The initial two-workload harness does not cover indexes, joins, multi-client access
or all durability contracts. A result for one case cannot establish general parity.

Report compiler, build flags, CPU, memory limits, filesystem, dataset, SQL, indexes,
concurrency, isolation and synchronization policy. Keep memory and file modes and
instrumented and optimized builds separate. Retain raw samples and uncertainty.
Use a second external engine for analytical comparisons once the required SQL is available.
Reject comparisons that trade durability, isolation or correctness for throughput.

## Format experiments

V3 uses 16 KiB pages. Compare 4, 8, 16 and 32 KiB in isolated experiments on
point reads, ingestion, scans, dirty working sets and recovery. Any later wire
geometry change needs a separate decision and migration evidence. The first
product uses a separate WAL. AUTO physical changes remain deferred until manual
layouts and snapshot-safe consolidation are stable.

## First complete milestone

The first complete functional milestone is the complete relational HTAP product on
macOS, as described in the target architecture. This baseline does not mark it complete.
Additional Apple OS/ISA admission and native campaigns follow the macOS acceptance
priority. Non-Apple ports are outside scope. Algorithm
choices must use explicit invariants, bounded resource/complexity analysis and
measured tradeoffs; a claim to use all newest techniques is not an acceptance test.
