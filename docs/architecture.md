# Architecture

GlifiStore is an embedded relational database prototype for native macOS.
Its C++23 engine manages recent rows and consolidated columns under one
catalog and one commit authority. Each transaction sees one snapshot.

[First session](doxygen/using-glifistore.md) ·
[Runtime guide](doxygen/architecture.md) ·
[V3 runtime defaults](#v3-runtime-defaults) ·
[Architecture book](doxygen/book.md)

## The engine that runs today

The CLI and the C++ API use the same execution paths. An explicit transaction
sees its own staged changes on top of its starting snapshot.

```mermaid
flowchart TD
    sql["SQL statement"] --> mem["Memory catalog"]
    sql --> file["V3 root epoch"]
    mem --> evaluate["Bind and evaluate"]
    file --> evaluate
    evaluate -->|SELECT| result["Owned rows or QueryPages"]
    evaluate -->|Write| staged["Private changes"]
    staged -->|Commit| publish["Commit authority"]
    publish -->|Memory| catalog["Publish catalog"]
    publish -->|File| persist["Apply V3 commit protocol"]
    persist --> epoch["Publish root epoch"]
```

Grammar, Storage and Engine are independently buildable components. The grammar
compiler produces tables during the build. Storage handles checked pages and
bytes. Engine owns the catalog and transaction policies and invokes storage
when a file-backed writer publishes a change. The supported query shapes select
checked execution paths during binding and evaluation.

| Area | Implemented path |
| --- | --- |
| File ownership | One exclusive V3 main/WAL pair. Open admits the roots and SQL catalog metadata. Row, index, segment and overflow payloads are checked as they are reached. |
| Visibility | Memory databases pin an immutable catalog. File transactions pin a registered root epoch and read changed tables through their private staged view. Stable RowIds and table revision dependencies govern visibility and publication. |
| Query execution | Scalar cursors and typed point, range and reduction strategies share binding, comparison and work accounting. Relational sources and eligible intermediates can use private pages. |
| SQL output | The owning API returns rows in memory. The paged API delivers owned batches from a completed statement and can stage file-backed output in private pages. |
| Writes and placement | Checked sparse autocommit plans and streamed private replacements feed one commit authority. Delta rows and explicit consolidation share stable row identities and visibility. |
| Reclamation | The explicit maintenance operation checks the current graph and retained-reader horizon before making unreachable addresses available as durable Reserve credits. |
| Recovery operations | [Current-content verification](spec/models/v3-current-content-verification.md) checks graph and key coverage. [Verified physical backup](spec/models/v3-verified-backup.md) settles the owner, checks the transferred bytes and publishes a new main only after synchronizing its private WAL. |

## V3 runtime defaults

`Database::open(path)` uses the public [DatabaseOptions](../include/glifistore/database.hpp)
defaults. Durable policies apply to file owners. Eligibility depends on the
checked plan and pinned epoch. The [open implementation](../src/core/database.cpp)
passes the selected policies to the [pager](../src/storage/paged/file.hpp).

| Area | Default behavior | Explicit choices | Experimental or open |
| --- | --- | --- | --- |
| Writer | One publisher serializes durable generations. `enable_large_cow_commit` admits eligible fresh tails from 4,096 full frames. | `enable_cow_commit` broadens COW admission. `enable_tail_intent` requests a sealed tail and excludes automatic COW. `collect_commit_metrics` enables [publication receipts](development/commit-benchmark.md). | — |
| Synchronization | File barriers use [Darwin full synchronization](../src/platform/darwin_file.hpp). A covered fresh successor can acknowledge after WAL synchronization and completed home transfer, before the main-file barrier. | `retain_small_redo` keeps eligible installed records after home synchronization. | Physical power-loss qualification remains open. |
| Checkpoint | [Automatic small commits](spec/models/v3-automatic-small-deferred-commit.md) bound a fresh redo chain to eight records and 1 MiB. A full or incompatible prefix settles before the next record. Close may leave synchronized redo. | `checkpoint()` settles redo without advancing the SQL generation. `enable_deferred_checkpoint` extends deferred retirement. A positive `checkpoint_release_interval` schedules sparse release on unconditional checkpoints. | Background checkpoint scheduling remains open. |
| Limits | [Catalog and result caps](../src/core/state.hpp) apply independently. A table admits up to 1,000,000 rows. The catalog admits 30,000,000 cells and 320 MiB. | `max_workers` and `max_waiting_readers` tune participation and queueing within the [open-time bounds](../src/core/database.cpp). | Query-wide memory governance remains open. |
| Group commit | [Automatic admission](spec/models/v3-automatic-group-admission.md) considers overlapping bounded UPDATE and DELETE histories. Compatibility checks govern every shared publication. | `enable_group_commit` requests group preparation without the overlap hint. Leave it off and set `enable_automatic_group_commit` to false for individual publication. | General transaction grouping remains open. |
| Recovery | Open resolves admitted WAL before exposing the catalog. After an indeterminate publication release all handles and reopen to reconcile the outcome. | `check_integrity()` audits the current generation. `backup_to()` verifies a physical copy at a fresh path. | Physical device and filesystem qualification remains open. |
| Analytics | Eligible resident scans, projections and exact reductions can share a bounded CPU executor. Consolidation runs on explicit request. | `enable_parallel_queries` admits parallel row materialization. `enable_catalog_wide_consolidation` and `enable_paged_consolidation` select eligible consolidation strategies. | [Metal experiments](development/macos-optimization.md#metal-placement) require a separate build. Automatic layout remains deferred. |

## The first complete product target

[ADR 0024](adr/0024-final-paged-htap.md) selects the architecture for the first
complete product. The target contracts cover the [v3 wire format](spec/storage-v3.md),
[publication, recovery and retirement](spec/models/final-paged-htap.md), and
[SQL, HTAP and migration](spec/final-htap-integration.md). Implementation and native
acceptance follow the [final integration gates](roadmap.md#final-integration-gates).
The [V3 file foundation](spec/models/v3-file-foundation.md) implements
canonical envelopes and boundary admission. The active file owner adds
checked page reads, retained roots, durable Reserve credit reuse and explicit
reclamation to that foundation.

## Apple-only platform boundary

GlifiStore targets Apple platforms exclusively, with native macOS as the current
admitted OS. Local execution evidence is from macOS arm64; it does not qualify
Intel macOS or every filesystem/device on a Mac. Operating system and instruction
set remain separate axes. SQL, transaction authority and checked `.gsdb`/WAL codecs
remain C++23 with one semantic and wire contract.

[ADR 0029](adr/0029-apple-only-product.md), the
[platform model](spec/models/platform-boundary.md) and the
[Apple-only admission model](spec/models/apple-only-admission.md) define the boundary.
Production native headers, OS detection, Darwin file ownership and ISA-specific
kernels belong under `src/platform/`. A common private VFS facade owns the single
Darwin backend by value, without virtual OS dispatch or per-operation selection
allocation. Native specialization must preserve errors, ownership, synchronization
order and recovery outcomes.

CMake rejects non-Apple targets and checks compiler/SDK agreement for macOS.
Other Apple OS families, simulators and Catalyst are not silently treated as macOS.
Native builds are required until host grammar/audit tools and any target runner
have a reviewed bootstrap contract. Cross-compilation is rejected;
architecture/SDK settings alone do not qualify universal or cross-architecture
execution. Swift and XCFramework distribution require their own integration scope.

Default flags do not use `-march=native`, pin a particular Apple processor or enable
fast-math. Architecture, SDK and deployment settings are explicit CMake/toolchain
inputs. Selected macOS arm64 kernels cover storage CRC32C, lexer whitespace and
quoted bytes, packed BIGINT ranges and matches, and fixed-width block validation.
The [macOS optimization guide](development/macos-optimization.md) covers these
paths, their reference implementations and the opt-in Metal experiments.
Additional optimized defaults require portable-reference
equivalence, defined error and floating-point behavior, and retained native
measurements. Optimization must preserve the common wire
format and public semantics; a port must not create an OS-specific format or
serialize a native ABI layout. Binary C++ ABI compatibility across operating
systems, compilers or standard libraries is not implied.

## Hybrid storage and visibility

A durable table's descriptor binds its schema, versioned row directory
and any primary index or column segment. The index supports a single key
column or an ordered [pair of nonnullable BIGINT columns](spec/models/v3-bigint-pair-primary-index.md).
A stable RowId resolves to one row record, segment position or tombstone
in that generation. Typed row records carry scalar values and overflow witnesses.
Consolidated BIGINT rows and eligible [mixed fixed-coordinate rows](spec/models/v3-typed-coordinate-segments.md)
can use an immutable segment directory and column blocks. The reader checks the RowId
and version witness before using a reached segment value. A checked point
update can place a newer row overlay at the same directory position. Other
changes can stream a replacement layout. [Checked rows](spec/models/v3-paged-table-read.md) ·
[Durable column segments](spec/models/v3-durable-column-segments.md) ·
[Streamed table replacement](spec/models/v3-streamed-table-replacement.md)

Counted directory branches carry cumulative child live-row counts.
A complete checked catalog proof binds them to the directory's exact
qualified reference. Admitted fragmented-row updates can then derive
their encounter ranks without reconstructing the whole row stream.
[Order-statistic directory](spec/models/v3-order-statistic-row-directory.md)

A scan resolves one snapshot and emits each selected live row once.
Consolidation publishes a successor atomically and preserves each row's
identity. A checked row-backed logical placement can advance the table
revision and consolidated prefix while retaining its exact physical graph.
Pinned older snapshots retain their roots. Their reachable
pages remain protected until those readers release their owners.

The memory catalog shares immutable schema, row-directory sections and
column blocks across snapshots. File-backed SQL resolves rows and metadata
from checked pages and bounds row payload throughout private preparation.
With `enable_paged_consolidation`, eligible dense tables can reuse clean
column groups across an explicit consolidation. The [incremental path](spec/models/v3-incremental-column-groups.md)
rewrites up to eight dirty groups per request and updates the manifest and
affected locator paths. Segment identity, row versions and logical revision
stay unchanged. Larger changes fall back to full staging.
Automatic placement, background consolidation and general predicate-level
conflict detection remain product work.

## Storage modes

`CREATE TABLE ... STORAGE ROW|COLUMN|HYBRID` records the requested layout. All modes
must use the same catalog and commit authority. Mode names alone do not establish
an optimized physical implementation. `STORAGE AUTO` is reserved and rejected until
workload statistics, policy stability, migration and snapshot safety are implemented.

| Workload | Target preference |
| --- | --- |
| Primary-key lookup, frequent updates | ROW |
| Telemetry, large aggregations | COLUMN |
| Transactional application and reporting | HYBRID |
| Changing workload | AUTO, deferred |

## Current persistence

[Storage V3](spec/storage-v3.md) defines 16 KiB pages, references qualified
by physical ID and birth generation, two main-file anchors and a separate
redo WAL. The pager recovers any admitted complete WAL before exposing the
selected RootSet. SQL open checks the catalog metadata and pins its root
epoch. Reopening leaves row data and column payloads on disk. Subsequent
reads check the pages needed for their bound query.

Autocommit has checked shape-specific create, insert, update and delete
plans. Other file writes use the private paged catalog and streamed
replacement publisher. It publishes one generation for the entire write
set and keeps unchanged table descriptors reachable. Explicit consolidation
can persist a native segment for an admitted BIGINT shape. A retained
row-backed placement uses the exact checked catalog checkpoint and retains
the schema, index, directory, row and overflow references. The
`enable_paged_consolidation` option admits a bounded direct preparation path
for eligible dense fixed-coordinate schemas, including nullable and mixed
coordinate groups. It retains checked clean groups and rewrites admitted
dirty groups through the same immutable directory authority.
[Public SQL publication](spec/models/v3-public-sql-publication.md) ·
[Explicit consolidation](spec/models/v3-paged-consolidation.md)

A complete checked two-BIGINT pair index and its exact predecessor owner
can prepare a single admitted UPDATE or DELETE through bounded key and row
paths. The private overlay retains only the selected row and reconstructs
the ordinary successor if a subsequent operation requires it. Selected
ordered ranges and independent JOIN operands read the required typed lanes
through the same checked paged cursor. The exact owner, projection mask,
logical work and error order govern reuse. [Pair mutation preparation](spec/models/v3-bounded-pair-preparation.md) ·
[Projected SELECT ranges](spec/models/v3-paged-ordered-and-aggregate-select.md) ·
[JOIN pipelines](spec/models/v3-paged-joins.md).
Consecutive exact BIGINT primary hits can reuse a checked unchanged leaf
descent during the independent catalog census, debiting the ordinary logical
page visits. A broad independent projected JOIN range transfers its complete
private typed row owner directly to the derived operand after the full checked
scan and window charge. [Checked census](spec/models/v3-catalog-census-reuse.md).

The ordinary writer protocol admits destination pages before arming the WAL. It synchronizes
the complete WAL, installs the after-images and synchronizes the target
anchor in its parity slot. Alternating mode retains the exact base anchor.
Mirrored mode also synchronizes the second target anchor. The writer retires
and synchronizes the WAL before publishing the new epoch. Complete redo
recovery restores an equal target pair in guarded repair order. Staged commit and
recovery coalesce checked consecutive destinations inside ordinary four-frame
windows or admitted large staged 32-frame windows. Gaps and singleton writes keep
their exact order. The protocol keeps a recoverable redo authority across
partial native transfers. [Alternating anchor model](spec/models/v3-alternating-durable-anchors.md) ·
[Bounded commit transfers](spec/models/v3-bulk-commit-transfer.md) ·
[Native observations](../engineering/evidence/native-v3-wal-apply-2026-12-15/README.md)

The default `enable_small_deferred_commit` policy admits the checked small
redo profiles when no explicit retained-redo, sealed-tail or COW preference
takes precedence. The explicit `enable_deferred_checkpoint` profile also
admits deferred retirement of other fully installed successors. The strictly
fresh deferred redo chain is bounded to eight records and one MiB. Its complete synchronized redo
and completed home transfer permit SQL acknowledgement before the main
anchor barrier. Checkpoint synchronizes the latest home boundary and then
retires the chain. Recovery validates and replays all complete records.
[Deferred home checkpoint](spec/models/v3-deferred-home-checkpoint.md) ·
[Automatic small deferred commit](spec/models/v3-automatic-small-deferred-commit.md)

[`checkpoint_if_needed(n)`](spec/models/v3-conditional-checkpoint.md)
returns `false` below a positive threshold of `n` pending physical records
and `true` after successful settlement. `try_checkpoint_if_needed(n)` tries
each required lock once and can return `busy`. Both calls settle redo
synchronously and skip sparse release. Use `checkpoint()` for an
unconditional checkpoint and any scheduled sparse release.

With `enable_cow_commit`, or the default `enable_large_cow_commit` policy
for at least 4,096 complete logical frames, an admitted fresh contiguous tail uses a
160-byte metadata intent, binding the exact predecessor and target roots
and the complete virtual ordered image stream. Recovery validates the
provisional target before selecting it or restoring the checked predecessor.
The protocol retains ordered WAL, main-file and WAL retirement
synchronizations. Other destination geometries use their existing
checked protocols. The private page staging owner can be released after its
last checked physical use. [COW intent](spec/models/v3-cow-intent.md) ·
[Consuming staged publication](spec/models/v3-consuming-staged-publication.md)

`reclaim_pages()` makes selected unreachable internal addresses eligible for
reuse. It requires a checked graph and a safe reader horizon, publishes the
credits through the same WAL protocol and leaves the file high water intact.
Bounded qualified table subgraph witnesses can contribute their previously
checked occupancy and original logical work when the current descriptor is
unchanged. A publication that overwrites an old address retires intersecting
witnesses. The bounded dense fixed-width row-page proof can survive a compatible
path-copy descriptor change and composes with the containing table proof.
The current graph and allocation checks still govern every reached locator.
[Dense row reachability](spec/models/v3-dense-row-reachability.md) ·
[Explicit reclamation](spec/models/v3-page-reclamation.md) ·
[Incremental reachability](spec/models/v3-incremental-reachability.md)

## Transactions

Transactions retain one committed view and can read their own successful
statements. Durable private tables own checked row frames or an admitted sparse
replacement over the retained root. A failed statement preserves the prior
transaction view. Commit checks observed table existence and revisions under
one authority. Compatible disjoint changes can rebase, while a changed
dependency conflicts. Destruction discards uncommitted changes. A returned
post-arm transfer or synchronization failure is indeterminate and requires
reopen to reconcile the durable outcome.
[Private paged SQL transactions](spec/models/v3-private-paged-sql.md) ·
[Concurrent table writers](adr/0013-concurrent-table-writers.md)

Cold native catalog measurement may reuse checked inline primary-index
path frames and establish exact closure by consecutive slot coverage.
It retains the original logical page-read count and the reached row,
fence, ownership and key identity checks. The exact extent is then bound
to the current immutable owner for subsequent private preparation.
[Catalog census reuse](spec/models/v3-catalog-census-reuse.md)

Committed generations use bounded hazard-protected atomic publication, as specified
in [concurrency v1](spec/concurrency-v1.md) and [ADR 0003](adr/0003-cpp23-concurrency.md).
Readers acquire immutable snapshot owners without the commit mutex. A
file-backed autocommit SELECT [pins its snapshot](adr/0110-v3-admitted-read-snapshot.md)
after obtaining a cache lane and shared file access. It can therefore see
a commit that completed while it waited. An explicit transaction keeps its
original snapshot.

`Database::query_with_admission()` accepts a stop token and a monotonic
deadline for an autocommit SELECT. By default the checks end before evaluation.
Set `ReadAdmission::check_execution` to check during initial file-gate
contention, at file scan boundaries and before successful delivery.
[Withdrawal is cooperative](spec/models/bounded-read-withdrawal.md).
I/O and private operators can delay the response.

Durable writers serialize preparation and publication with a writer mutex
and acquire exclusive file ownership for metadata changes. A checked
fresh-tail or admitted predecessor-RootSet transport can temporarily release
the file gate while older pinned readers proceed. Pinning a snapshot and
completing a file-backed statement therefore have different progress
properties. Native atomic metadata, shared-owner
lifetime, blocking worker coordination and storage I/O each have their
own progress contract. The dependency protocol uses table granularity.
Admitted primary-predicate histories validate stable RowIds, record versions
and enumerated absences across independent membership changes within the
original SQL work envelope and across separately written tables. The mixed
UPDATE/DELETE refinement applies to row-backed erasures and keeps exact
row, cell and byte extents under the current owner.
With `enable_group_commit`, up to eight overlapping compatible callers
with at most 64 disjoint observed table/key pairs share one durable publication under
the same writer authority. A group containing erasure changes one table.
The adaptive group preference also admits the established bounded publisher
when prospective compatible mutations overlap, while the individual path remains
available for a single writer. [Adaptive group admission](spec/models/v3-automatic-group-admission.md).
The ordinary table dependency guard governs
other SQL histories. Unbounded predicates, SELECT dependencies and complete
serializable isolation remain separate verification obligations.
[Exact-hit dependencies](spec/models/v3-row-version-validation.md) ·
[Bounded predicates](spec/models/v3-bounded-predicate-validation.md) ·
[Bounded erasure rebase](spec/models/v3-bounded-erasure-rebase.md) ·
[Bounded group commit](spec/models/v3-bounded-group-commit.md) ·
[Durable SQL snapshots](spec/models/v3-durable-sql-snapshots.md)

For [per-transaction observation](spec/client-semantics-v1.md), enable
`collect_commit_metrics` at open and use `Transaction::commit_with_metrics()`.
The publisher copies the measured generation into each interested request
before releasing writer ownership. Track the number of logical callers
separately from physical transfers. For example, two callers sharing generation
42 each see its full I/O, so a per-owner byte total includes generation 42 once.
The sample excludes private preparation, group admission and later checkpoint.
Measure those boundaries at the caller. A failed acknowledgement requires
the same reconciliation as ordinary commit.

## Parallel execution

Partition independent work by row ranges or output columns. Each task reads
stable inputs and owns a disjoint destination. Join the work before the caller
consumes results, installs new segments, or starts publication. The caller owns
logical SQL order, error reporting and commit decisions.

Use one bounded executor per database for synchronous batches. Under contention,
an operation can continue on its caller thread after the pool rejects admission.
The participant cap applies to each admitted batch. Independent transactions and
database instances can run concurrently. Eligible bound scans, projections and
exact reductions can use the default batch path. Parallel row materialization
and a batch across eligible tables during explicit consolidation are separate
opt-ins. Each operator preserves its SQL encounter order, work charges and first
error. See the [operator admission model](spec/models/default-parallel-admission.md)
and the [engine admission model](spec/models/parallel-engine-admission.md).

## Execution algebra

Each operator defines one logical result, work budget and order of failure.
Binding and the available evidence determine which reader can supply it.

```mermaid
flowchart TD
    bound["Bound operation"] --> choice{"Eligible strategy"}
    choice -->|Fallback| ordinary["Ordinary reader"]
    choice -->|Typed scan| typed["Typed reader"]
    choice -->|Probe| indexed["Key lookup"]
    ordinary --> rules["Shared comparisons and work accounting"]
    typed --> rules
    indexed --> rules
    rules --> rows["Owned result"]
    rules --> writes["Private mutation"]
```

An ordinary comparison accepts a subset of less, equal and greater. Reversing
the operands reflects that subset. SQL UNKNOWN and NULL-safe equality are
handled by separate policies. The ordinary and typed row readers feed the same
decisive-prefix fold. IN, ANY and ALL share the eager comparison reduction.
Their identities differ, and every candidate keeps its checked evaluation.

The complete-key predicate and the ordered TEXT window share a bounded
conjunction traversal. Their access strategies require different shapes and
the same checked comparison relation. The ordered BIGINT and TEXT windows
then share logical work and pagination accounting. Memory and file mutations
share a scoped guard for provisional write registration. Each strategy
installs its prepared private work before the existing commit authority
decides visibility.

The [execution algebra model](spec/models/execution-algebra.md) defines the
conditions under which a strategy can replace ordinary evaluation. Results,
SQL work, first failure and snapshot ownership all participate in that check.
The [system algebra](spec/models/system-algebra.md) follows these obligations
through the frontend, catalog, workers, publication, storage, native kernel
dispatch and tooling. Each boundary identifies which observations a physical
specialization must preserve.

## SQL frontend and grammar tooling

The normative target is [SQL:2023 with applicable published corrigenda](spec/sql-conformance.md),
as selected by [ADR 0002](adr/0002-sql-standard-determinism.md). An official ISO
BNF XML artifact is pinned separately from the local EBNF subset. Structural
source auditing does not prove full parsing or semantic conformance. The target
strict SQL mode and separately enabled physical-storage extensions remain to be
implemented; current runtime syntax and behavior are unchanged by that decision.

The grammar subproject targets EBNF analysis, NULLABLE/FIRST/FOLLOW computation,
conflict diagnostics and generated C++ artifacts. The runtime frontend combines
recursive descent for statements with Pratt parsing for expressions. Lexing borrows
input for the duration of parsing. The resulting AST owns its strings and values.
AST/visitor generation through annotations remains a separate feature until proven.
Import must preserve every source construct and textual-rule marker, with reviewed
correction provenance. The current handwritten parser's equivalence to generated
grammar artifacts remains unproven.

For repeated SQL text, a one-entry thread-local cache can reuse eligible
ASCII statements after an exact byte comparison. C++ callers can also
use [`Database::prepare()`](spec/models/explicit-sql-preparation.md) to
retain immutable syntax across calls, threads and database opens. The
handle pins no snapshot. Each execution binds its own parameters and
resolves names against the caller's visible catalog.

[`Database::explain()`](spec/models/native-select-explanation.md) binds
SELECT text or a prepared SELECT against a fresh committed snapshot.
It can read metadata and describe eligible strategies without producing
query rows. Actual access choices and row-level failures depend on execution.

The [SQL surface](spec/sql-conformance.md) and
[client semantics](spec/client-semantics-v1.md) define the supported operators
and the resource limits at the public boundary. DATE, TIMESTAMP and exact
DECIMAL use typed coordinates. [Scalar representations](spec/scalars-v1.md)

## Paged execution and remaining limits

A native scalar cursor retains the checked source schema and can reuse its
binding only under the exact registered file, epoch owner and generation,
table name and schema allowance. It charges the ordinary metadata requests.
Each statement binds its own parameters, initializes fresh cursor and result
state, and checks reached data pages. The checked shortcuts include unary
typed point reads, reusable negative TEXT gaps, completed ordered windows and
eligible unfiltered counts. An admitted narrow BIGINT interval can validate
the whole inline record and read only the key lane on a nonmatching row.
For eligible inline TEXT scans, a borrowed view supports binary comparison
before allocating matching rows. The ordinary decoder handles declined
carriers with its checked evaluation order. [Paged table reads](spec/models/v3-paged-table-read.md) ·
[Ordered and aggregate SELECT](spec/models/v3-paged-ordered-and-aggregate-select.md)

File-backed joins, derived tables, LATERAL and supported expression subqueries
resolve their sources under the retained statement view. Large admitted
relation payloads and eligible DISTINCT, ORDER BY and GROUP BY intermediates
can promote to private pages. These owners retain bounded resident prefixes
and operator-specific metadata, including ordinal state where random access
requires it. The owning result still allocates its emitted payload.
`QueryPages` delivers a completed result with a bounded row and byte batch
and independent ownership. [Paged relational execution](spec/models/v3-paged-joins.md) ·
[Paged statement results](spec/models/v3-paged-statement-results.md)

The present SQL envelope admits up to 1,000,000 stored rows in a table and
30,000,000 catalog cells, subject to the 320 MiB logical catalog byte limit.
The native witness exercised 1,000,000 rows and 30 BIGINT columns in one
file. Query result, logical work and physical storage budgets apply
independently. [Capacity and measured envelope](spec/capacity-performance-targets.md)

The [execution target](spec/final-htap-integration.md) calls for a general
bounded pull executor with typed batches, validity bitmaps, selection vectors
and budgeted spill. The current specializations preserve scalar semantics
and include measured native kernels under the platform policy. Opt-in Metal
experiments have separate equivalence and measurement gates. General
cost-based planning, query-wide memory governance, automatic layout and
broader native qualification remain open.
[Native optimization guide](development/macos-optimization.md)

## Scope and references to study

macOS is the admitted operating system. ARM64 and x86_64 are instruction sets;
each admitted Apple OS/ISA combination requires its own native evidence.
An admitted CMake configuration is not platform qualification. Avoid external
runtime libraries; compiler/runtime and OS facilities remain necessary. API stability, CLI packaging
and SQL compatibility are later milestones.

Study embedded-database pager/VFS/recovery designs, DuckDB for vector execution,
HyPer and Umbra for HTAP, LeanStore for buffer management, LMDB for B+Tree/COW,
ClickHouse for compression,
Hyrise for hybrid storage/MVCC and Arrow for column layouts. These are design
references, not integrated dependencies or inherited guarantees.

## Algorithm selection discipline

Choose algorithms for stated invariants, bounded complexity, memory behavior and
measured workload characteristics. Favor explicit checked arithmetic, deterministic
recovery, immutable snapshot ownership and testable commit boundaries. Evaluate
indexes, compression, vector widths, CPU dispatch and cost models with correctness
and equivalence tests before performance comparisons. There is no blanket promise
that the newest published algorithm is appropriate or faster for this engine.

The first complete functional milestone targets **macOS**, with optimization work
concentrated on measured Apple workloads. Non-Apple ports are outside product scope;
additional Apple OS and ISA support requires explicit admission and native evidence.
A foundation test run does not establish complete HTAP functionality or universal
performance superiority.
