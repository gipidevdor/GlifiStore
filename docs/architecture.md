# Architecture

GlifiStore is an embedded relational database prototype for native macOS. This
document maps its C++23 implementation to the HTAP architecture it is building
toward. The [runtime guide](doxygen/architecture.md) follows individual calls
and snapshot owners, and the [first session](doxygen/using-glifistore.md) shows
the behavior from the CLI and C++ API.

## The engine that runs today

```text
CLI and C++ API -> parser -> owning syntax tree -> bind and evaluate
                                                        |
                                     visible catalog and table schemas
                                           /                     \
                                  private/visible delta     immutable column base
                                                        |
                             write candidate -> one commit authority
                                                     /            \
                                      publish in memory      main + redo WAL
                                                                    |
                                                          publish after success
```

Grammar, Storage and Engine are independently buildable components. The grammar
compiler produces tables during the build. Storage handles checked pages and
bytes. Engine owns the catalog and transaction policies and invokes storage
when a file-backed writer publishes a change. The supported query shapes select
checked execution paths during binding and evaluation.

| Area | Current implementation | Target design |
| --- | --- | --- |
| Query execution | Bounded SQL frontend, typed binding, shape-specific scans, probes, joins and reductions | General typed batch execution and cost-based plan selection |
| Visibility | Immutable catalog generations and table-level write-dependency checks | Stable record identities, page-backed visibility and retirement |
| Placement | Delta rows and explicit consolidation of eligible column data | Automatic placement, background consolidation and bounded reclamation |
| File ownership | Native V3 pages and redo WAL, with a checked SQL catalog reconstructed on open | Lazy table admission, demand-paged execution and durable page retirement |

## The first complete product target

[ADR 0024](adr/0024-final-paged-htap.md) selects the architecture for the first
complete product. The target contracts cover the [v3 wire format](spec/storage-v3.md),
[publication, recovery and retirement](spec/models/final-paged-htap.md), and
[SQL, HTAP and migration](spec/final-htap-integration.md). Implementation and native
acceptance follow the [final integration gates](roadmap.md#final-integration-gates).
The internal [v3 file foundation](spec/models/v3-file-foundation.md) implements
the canonical envelopes, root-only open, checked page reads and an append-only
WAL profile. The SQL engine uses this owner for file databases.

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

## Hybrid storage target

The target combines immutable column segments and a transactionally visible
row delta. Each table owns a versioned row directory. Its stable row IDs resolve
to one record, segment position or tombstone in the visible generation. Indexes
use those IDs. A logical update creates a new visible version, and consolidation
preserves the row identity while changing its location.

A scan must resolve visibility at one snapshot and emit each visible row once.
Consolidation publishes a new physical generation atomically and retains older
versions until active snapshots no longer need them. Reclamation and visibility are
separate decisions. No target design permits two independently committed copies.

The first engine uses immutable whole-catalog generations with table dependency
validation. Disjoint-table writers may prepare concurrently and commit from the same
snapshot; observed-table revisions and existence are checked before a private merge
into the current catalog. Same-table writers still conflict. This demonstrates
snapshot retention and integration, not scalable record-level MVCC. Explicit consolidation is a prototype;
background scheduling, retention accounting and GC require additional proofs.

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

[Storage V3](spec/storage-v3.md) defines 16 KiB pages, checked references,
catalog and row-directory roots, typed records, overflow, unary key indexes
and a separate redo WAL. The SQL publisher prepares one generation for the
transaction's complete write set and keeps unrelated table roots reachable.
On open, the catalog walker checks the selected graph and reconstructs the
SQL tables. Stable row identities are independent of ordinal positions and
column placement. [Public SQL publication](spec/models/v3-public-sql-publication.md)

SQL consolidation builds immutable column data in memory and persists
the consolidated prefix through the same V3 descriptor. Reopen rebuilds
those column owners from the checked typed rows. Page-native column
segments, streaming SQL and content-page reclamation remain subsequent
[architecture milestones](roadmap.md#final-integration-gates).

## Transactions

The intended initial isolation level is Snapshot Isolation. MVCC alone is not a
serializability claim. Serializable requires a specified conflict protocol and
anomaly tests. The baseline retains immutable generations and rejects conflicting
writers conservatively; transactions roll back on destruction unless committed.
Persistence succeeds before a new committed generation is published to readers.
An ambiguous I/O outcome is reconciled by reopen rather than automatic retry.

Committed generations use bounded hazard-protected atomic publication, as specified
in [concurrency v1](spec/concurrency-v1.md) and [ADR 0003](adr/0003-cpp23-concurrency.md).
Readers pin immutable shared snapshots without the commit mutex. The writer
authority serializes persistence. A lazy, bounded executor can prepare eligible
scans, writes, column ranges, checksums and other independent work. Its workload
and participant bounds decide admission. Optional modes can also materialize
SELECT input or batch consolidation across tables. Native atomic metadata, shared-owner lifetime, blocking worker coordination
and storage I/O have separate progress contracts. Each worker accepts one
borrowed batch job through a handoff slot. Persistence retains its serialized
authority.

The baseline SELECT reads a const pinned catalog. Private working catalogs
share const publication ownership prepared before commit I/O, and published
values remain immutable. [ADR 0013](adr/0013-concurrent-table-writers.md) changes conflict admission to
table dependencies. WAL writes and publication remain ordered by one commit
authority. Performance benefits remain benchmark hypotheses.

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

```text
  SQL and parameters -> checked binding -> relation, fold and output order
                                                  |
                ordinary reader <- physical admission -> typed reader or key lookup
                         \                        |                        /
                          -> shared comparison and logical work rules <-
                                                  |
                             owning rows or checked private mutation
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
input for the duration of parsing; the resulting AST owns its strings and values.
AST/visitor generation through annotations remains a separate feature until proven.
Import must preserve every source construct and textual-rule marker, with reviewed
correction provenance. The current handwritten parser's equivalence to generated
grammar artifacts remains unproven.

The supported SQL subset and explicit rejections are documented in the frontend
and client specification. DATE, TIMESTAMP and exact DECIMAL must receive real value
representations; they must not silently become approximate doubles or untyped text.

## Execution and optimization target

The [execution target](spec/final-htap-integration.md) uses a bounded pull
executor with typed batches, validity bitmaps and selection vectors. A portable
scalar path supplies the semantic reference. Oversized values use pinned chunk
readers, and sort and aggregation can spill within a per-query budget. The
existing owning result API collects a complete result within its bounds.
Current segments can store dense non-null BIGINT columns in native cells and
use tagged `Value` cells for other supported layouts. Eligible loops use
measured native paths under the platform policy. The opt-in Metal experiments
have their own equivalence and measurement gates. See the
[native optimization guide](development/macos-optimization.md) for the current
kernels, dispatch conditions and evidence.

Ordered `TEXT` primary keys use the immutable delta's existing string bytes
and a checked row-order witness. Typed byte comparisons locate a unary key,
a full composite key, or the bounds of an ordered range. Positional batches
check new rows and the boundary with their predecessor before staging private
blocks. The SQL execution witnesses belong to the checked catalog.
[Key lookup](spec/models/memory-primary-key-lookup.md) ·
[TEXT ranges](spec/models/ordered-text-range-select.md)

The cost optimizer will require cardinalities and statistics for predicate and
projection pushdown, constant folding, join order, segment pruning, index choice
and parallel operators. Template specialization is a measured implementation
choice, not a substitute for a cost model or profiling.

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
