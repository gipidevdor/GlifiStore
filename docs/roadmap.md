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
| 09 Optimization | Apple-native profiling, cache locality, measured kernels and broader SIMD dispatch | Native macOS measurements, reference/fallback equivalence, ISA matrices and fair external-engine comparisons |
| 10 Distribution | Stable C++ API, CLI, compatibility and Apple packaging | Consumer builds, upgrade/reopen matrix and release gates |

The executable baseline integrates parts of Foundation, SQL and Transactions.
SQL opens V3 catalog metadata and reads the admitted relational sources
through checked table pages. The result reader delivers bounded SQL
batches. Durable exact-coordinate segments and eligible point writes share unchanged
pages. General writes stage changed table rows and after-images on disk.
Explicit transactions query their private pages before committing a checked
set of changes to the current root. Explicit maintenance can certify
unreachable pages for reuse. Variable-width and approximate column codecs, a cost optimizer
and AUTO policy remain open.

## Architecture refinement sequence

The next milestones preserve V3 and its single catalog and transaction
authority. Each operator or persistence transition has its own refinement
and native qualification boundary. The local implementations advance these
milestones through bounded profiles; the final requirements remain open.

| Milestone | Implemented refinement | Remaining dependency |
| --- | --- | --- |
| Incremental transactions | [Bounded keyed write set and mixed structural batch path copy](spec/models/v3-sparse-transaction-write-set.md), concurrent private preparation, [logical and physical table revisions](spec/models/v3-logical-table-revisions.md), [row-version validation](spec/models/v3-row-version-validation.md), [bounded primary predicate and phantom validation](spec/models/v3-bounded-predicate-validation.md), [bounded primary erasure rebase](spec/models/v3-bounded-erasure-rebase.md), [bounded two-BIGINT pair mutation preparation](spec/models/v3-bounded-pair-preparation.md) and [checked cold catalog path, same-leaf and typed pair census reuse](spec/models/v3-catalog-census-reuse.md) and [synchronous checked cold compound absence](spec/models/v3-pair-index-refinement.md#synchronous-authoritative-fixed-width-absence-i) | Persistent incrementally maintained catalog extent proofs, elimination of the independent first-miss census on untrusted reopen, general typed/massive edits, concurrent insert identity and pair predicate rebase, SELECT and unbounded predicate dependencies |
| Bound relational execution | [Local bound scalar roots](spec/models/borrowed-select-input.md#execution-private-bound-scalar-roots), [typed selective row and column range scans with exact owner/lane-qualified reuse](spec/models/v3-paged-ordered-and-aggregate-select.md#projection-qualified-dense-range-extent-i), [compact cold independent JOIN range acquisition and reuse](spec/models/v3-paged-joins.md#same-interval-reuse-after-a-cold-dense-operand), [single completed broad projected owner transfer](spec/models/v3-paged-joins.md), [representative-only terminal grouping](spec/models/v3-paged-joins.md#complete-terminal-fold-without-member-coordinates), JOIN source storage and compound equality strategies, [bounded independent pair-coordinate pipelines](spec/models/v3-paged-joins.md#independent-pair-pipelines-i), bounded resident keys/ordinals, compact direct BIGINT ordering and packed BIGINT relational rows within [database-wide resident relational row credit](spec/models/operator-memory-authority.md) | Independent typed relational IR, [logical resource accounting](spec/models/relational-logical-work.md), general cost optimizer, lower cold range validation cost, broad JOIN result production and ordering, general projected source ownership, vector operators and shared admission for other memory/spill domains |
| Compact paged storage | [Contiguous TEXT overflow](spec/models/v3-contiguous-overflow.md), compact row records and [counted order-statistic directories](spec/models/v3-order-statistic-row-directory.md) for admitted sparse SQL, [incremental table reachability](spec/models/v3-incremental-reachability.md), [checked dense row-page maintenance](spec/models/v3-dense-row-reachability.md), [two-BIGINT composite primary indexes](spec/models/v3-bigint-pair-primary-index.md), [fixed-key path copies and certified pair absences](spec/models/v3-pair-index-refinement.md), [checked pair publication and key replacement](spec/models/v3-pair-publication-witness.md), [checked dense unary leaf transfer](spec/models/v3-streamed-table-replacement.md#checked-dense-unary-leaf-transfer) and [explicit unreachable space release](spec/models/v3-unreachable-space-release.md) | General rank/select, more composite domains and general incremental key edits, secondary indexes, run encoding with checked split/merge, packed overflow tails, persistent reusable extents and generation-ordered retirement |
| Durable concurrency | Immutable roots, checked read overlap, [installed-redo prefix](spec/models/v3-retained-redo-prefix.md), [sealed tail intent](spec/models/v3-tail-intent.md), [metadata-only fresh-tail COW intent](spec/models/v3-cow-intent.md), [bounded deferred home checkpoints](spec/models/v3-deferred-home-checkpoint.md), [automatic bounded small-commit checkpoints](spec/models/v3-automatic-small-deferred-commit.md), [bounded multi-table primary-predicate group commit](spec/models/v3-bounded-group-commit.md), [adaptive bounded group admission](spec/models/v3-automatic-group-admission.md), [deferred installed-record retirement](spec/models/v3-installed-redo-retirement.md) and [consuming staged publication and large COW selection](spec/models/v3-consuming-staged-publication.md) | [General multigeneration redo proposal](spec/models/v3-multigeneration-redo.md), acknowledgement before home transfer, arbitrary grouped SQL histories, exact versioned page resolution, persistent checkpoint/retirement horizons and physical power-loss qualification |
| Hybrid placement | Existing durable BIGINT and [exact typed coordinate column segments](spec/models/v3-typed-coordinate-segments.md), [bounded incremental dirty nullable and mixed fixed-coordinate groups](spec/models/v3-incremental-column-groups.md), retained mixed TEXT/REAL row placement and explicit consolidation | General incremental typed/gapped groups, variable-width and approximate typed segments, segment statistics and adaptive background maintenance |
| Verification | [Finite abstract protocol exploration](spec/models/v3-finite-protocol-verification.md), [SQL metamorphic checks](spec/models/sql-metamorphic-verification.md), exact oracles and native fault and race profiles | Broader executable refinement, crash-device qualification, bounded mixed HTAP interference and SQL conformance evidence |

The [paired native qualification](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/README.md)
and [complete measurements](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/results.md)
cover checked dense leaf preparation, cold compound misses, terminal grouped
JOINs and explicit file release. The measured controls retain physical storage,
resident memory and durable checkpoint costs as separate outcomes.

The grouped redo and allocator transitions must be modeled together because
retained WAL versions participate in the safe reuse horizon. Record-granular
conflicts require stable logical revisions and checked absence/range
dependencies before a writer can merge additional same-table changes.
Cost-based selection follows verified physical operators and statistics;
estimates never grant authority to skip fallible SQL or page validation.

## Completed implementation steps

| Phase | Implemented scope | Next dependency |
| --- | --- | --- |
| 02 Storage | V3 qualified references, checked records and explicit page reuse and physical sparse deallocation within the reader horizon | Automatic maintenance and persisted free ranges |
| 03 SQL frontend | Structural IR import with pinned SQL/Foundation provenance | Full grammar and semantic admission |
| 04 Transactions | [V3 SQL publication](spec/models/v3-public-sql-publication.md) with one WAL, checked reopen, stable row identities and [paged private mutations and rebase](spec/models/v3-private-paged-sql.md) | Native durability qualification across filesystems and crash schedules |
| 06 Columns | Durable BIGINT and mixed exact typed coordinate segments, projected lanes and the checked [V3 block codec](spec/models/v3-bigint-column-page.md) | Variable-width/approximate encodings, adaptive placement and general typed projections |
| 09 Optimization | [Native scans and reductions](development/macos-optimization.md) with checked scalar equivalence | Matched end-to-end file workloads under V3 |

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
silently use a local CPU model, `-march=native` or fast-math. Selected ARM64
kernels for CRC32C, lexer scans and supported BIGINT operations have local
measurements. General typed-vector operators and broader runtime CPU feature
dispatch remain open. See the [native optimization guide](development/macos-optimization.md).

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
evidence before promotion. Live SQL uses the V3 persistence contract.

The [V3 storage foundation](spec/models/v3-file-foundation.md) reopens and
replays commits without loading the transitive page graph. Private staging
bounds after-image memory independently of WAL length. Reuse currently includes
durable Reserve pages and predecessor RootSets under the admitted guards.

[ADR 0030](adr/0030-v3-typed-pages.md) adds checked
catalog names, schemas, table descriptors, typed rows, overflow and ordered
keys, bounded page pins and epochs, allocation leaves and private reclamation
plans. The native V3 writer prepares new tables under the V3 WAL and
preserves existing table identities. Schema and text overflow preserve the
full admitted name and key extents.
[ADR 0032](adr/0032-v3-durable-reserve-credits.md) admits noncontiguous
reuse of durable reserved addresses through the existing WAL. The
[catalog row revision planner](spec/models/paged-catalog-row-revision.md)
composes a checked replacement row directory with a fresh descriptor and name
path. It preserves the previous root and schema-backed names through
publication and reopen. Explicit reclamation has a checked live-page census and
reader and recovery horizon guards. Long-retention and native recovery
qualification remain open.

V3 envelope, replay, reads and mutation plans use one reference geometry.
V3 indexed reads follow the bound catalog, index and row directory through
the cache. The row-replacement planner rejects an
off-path link that aliases its copied path before submitting any images.

The SQL runtime rejects earlier file envelopes. V3 schemas retain
ordered compound-key metadata. [Durable paged SQL](spec/models/v3-durable-sql-snapshots.md)
binds a retained root after open and after every commit. Durable
SELECT reads use checked row, index and column owners, including the
relational paths described in [paged joins](spec/models/v3-paged-joins.md).
A [durable BIGINT segment](spec/models/v3-durable-column-segments.md)
owns the consolidated prefix in column layout, with row pages for the
delta and for admitted point replacements.

| Area | Paged coverage | Remaining work |
| --- | --- | --- |
| Durable SELECT | Checked input cursors, private result payloads and a forward-only public page reader. Large indexed row intermediates page their frame offsets. Eligible reads reuse exact-epoch bindings and validated window or count information. Local scalar expressions can use private bound column ordinals. Bounded BIGINT ranges use checked native row or segment projections and retain the admitted lane extent for changed short intervals. Cold independent JOIN windows transfer their compact selected rows once. | Bound relational operators, broader shared operator memory authority, broad JOIN materialization and end-to-end resource measurements by operator. |
| Durable autocommit SQL | Paged CREATE, INSERT, UPDATE and DELETE with canonical accounting, typed row staging and a streamed writer. Eligible unary and two-BIGINT pair mutations use checked page-local publication. The bounded pair path also admits private preparation through the exact original row and indexed pair. Automatic small-commit selection uses the existing checked prefix transports. | General typed sparse compound preparation, pair predicate rebase, secondary indexes and broader copy-on-write mutation profiles. |
| Explicit transactions | Retained V3 roots, paged private writes and read-your-writes, including relational sources. A single WAL publishes the checked changes. The paged result reader owns completed output. | Native limits for extensive private write sets and retained reader horizons. |
| Storage maintenance | Explicit reclamation provides V3 reuse credits. [Checked physical release](spec/models/v3-unreachable-space-release.md) can return dead blocks while preserving logical extent and both durable graphs. [Streamed table replacement](spec/models/v3-streamed-table-replacement.md) provides paged consolidation with column groups for eligible BIGINT prefixes and checked retained row-backed placements. | Wider column encodings, placement policy and background maintenance. |
| Durable replay | The ordinary checked four-frame read window and an admitted large staged 32-frame window can group contiguous page writes. Rejection preserves the verified prefix and recovery stays under the single WAL authority. [Transfer model](spec/models/v3-bulk-commit-transfer.md) | Native durability qualification, including crash schedules and filesystem combinations. |

| Gate | Implementation order | Required witnesses |
| --- | --- | --- |
| V3 storage | Explicit superblock, page and WAL codecs, bounded replay, root-only open and checked page fault-in | Golden bytes and offset tests, exact old/target replay at each barrier, failed pre-arm preservation, bounded replay memory and lazy detection of damaged pages |
| Paged ownership | Immutable root acquisition, allocator and retirement ledger, bounded clean-page cache and private write plans | Begin/publish/reuse schedules, old incarnations rejected after reuse, retired pages kept while pinned, pinned-cache and disk/quota rejection, bounded allocator closure |
| ROW and cutover | Paged SQL catalog and indexed CRUD, variable-size and overflow records, multi-level point/range indexes and live V3 admission | Exact typed equality with reference workloads, ordered range oracle and split/merge, pinned and private visibility, earlier-envelope rejection with untouched files, and files larger than the declared RAM budget |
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
