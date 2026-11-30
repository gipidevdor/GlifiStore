# Architecture

GlifiStore is an embedded relational HTAP database written in C++23. This document
separates the target architecture from the first executable baseline. See
[ADR 0001](adr/0001-relational-htap-reset.md) for the intentional compatibility reset.

## One engine

```text
C++ API / CLI
      |
SQL lexer -> parser -> AST -> binder -> logical plan -> cost optimizer
                                                       |
                                      scalar / vector physical operators
                                                       |
                         shared catalog and transaction manager
                                                       |
                        snapshot visibility and record identities
                               /                      \
                      row delta                 immutable columns
                               \                      /
                          one persistence authority
                          main file + separate WAL
```

Grammar, Storage and Engine are independently buildable components. The grammar
compiler runs at build time; it is not a runtime dependency. Storage does not depend
on SQL. Engine combines the parser, catalog, transactions and storage contracts.

The baseline is deliberately smaller than the diagram: it does not yet contain a
cost-based optimizer, generalized relational algebra, all SQL types or all indexes.

[ADR 0024](adr/0024-final-paged-htap.md) selects the architecture for the first
complete product. The target contracts cover the [v3 wire format](spec/storage-v3.md),
[publication, recovery and retirement](spec/models/final-paged-htap.md), and
[SQL, HTAP and migration](spec/final-htap-integration.md). Implementation and native
acceptance follow the [final integration gates](roadmap.md#final-integration-gates).
The internal [v3 file foundation](spec/models/v3-file-foundation.md) implements
the canonical envelopes, root-only open, checked page reads and an append-only
WAL profile. The SQL engine continues to open v2 files.

## Platform boundary and macOS priority

macOS is the current functional, profiling and optimization priority. Local
execution evidence is from macOS arm64; it does not qualify macOS x86_64, Linux,
Windows or every filesystem/device on a Mac. Operating system and instruction set
are separate axes. The engine, SQL semantics, transaction authority and `.gsdb`/WAL
codecs remain shared portable C++23.

[ADR 0007](adr/0007-macos-first-platform-boundary.md) and the
[platform model](spec/models/platform-boundary.md) define the native boundary.
Production native headers, OS detection, owning file backends and
ISA-specific kernels belong under `src/platform/`. A common private VFS facade owns
the selected backend by value. Selection is static: macOS/Linux use the POSIX path and Windows has its
existing experimental native path. No virtual OS dispatch or per-operation
allocation is introduced for selection. Extraction preserves current system calls,
error classes and synchronization order; it does not qualify durability or add a
macOS performance improvement merely by moving code.

CMake admits target macOS, Linux and Windows explicitly and checks compiler/target
agreement. Other Apple OS families are not treated as macOS. Native builds are
required until host grammar/audit tools and any target runner have a reviewed
bootstrap contract. Cross-compilation is rejected; architecture/SDK configuration
alone does not qualify cross-architecture or universal execution.

Default flags do not use `-march=native`, pin a particular Apple processor or enable
fast-math. Architecture, SDK and deployment settings are explicit CMake/toolchain
inputs. The snapshot CRC32C and SQL quoted-token scanners have macOS arm64
implementations with portable reference paths. The [macOS optimization guide](development/macos-optimization.md)
describes these paths, the portable `COUNT(column)` specialization and the opt-in
Metal experiment. Additional optimized defaults require portable-reference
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

## Persistence

V3 fixes 16 KiB pages and a separate redo WAL. Two superblocks bind the
committed generation to a bundle of catalog and allocator roots. Checked
references pair page IDs with the birth generation. Individual CRC32C page
checks support root-only open and bounded fault-in. Copy-on-write preserves
the pages of pinned readers, and a retirement floor governs their reuse.
Integers use explicit little-endian codecs. [V3 storage](spec/storage-v3.md)

The current experimental container uses fixed logical pages and a redo WAL of
changed after-images, as specified in [storage v2](spec/storage-v2.md) and
[ADR 0008](adr/0008-incremental-page-wal.md). Small fixed-width changes need only
the affected data pages plus constant root/WAL metadata writes. Catalog encoding,
comparison and full payload CRC remain linear CPU work; variable-width changes
can dirty many pages. This is not the completed paged relational format.
[ADR 0012](adr/0012-current-snapshot-format-only.md) limits existing-main admission
to v2 roots. Rejection at this boundary preserves the file pair.
The independent [Foundation pager and buffer pool](spec/pager-foundation.md) provide
bounded page allocation, checksums, pins and explicit flushing for isolated tests.
Their mutable page format is not the SQL engine's persistence backend; integration
with transactional WAL and the final page layout remains open.
The [typed row component](spec/models/paged-bigint-rows.md) prepares BIGINT
point-index and record updates from one v2 generation. An opt-in file owner
can persist one bounded ROW table with multiple record pages and one index root.
Same-length edits with stable keys submit metadata and affected record image
updates through the same v2 writer. Ordinary point SELECT can follow the current
root. The existing immutable catalog supplies older and private views.
[ADR 0023](adr/0023-multipage-paged-commits.md)
No struct layout, host endianness or C++ allocator state is serialized.

## Transactions

The intended initial isolation level is Snapshot Isolation. MVCC alone is not a
serializability claim. Serializable requires a specified conflict protocol and
anomaly tests. The baseline retains immutable generations and rejects conflicting
writers conservatively; transactions roll back on destruction unless committed.
Persistence succeeds before a new committed generation is published to readers.
An ambiguous I/O outcome is reconciled by reopen rather than automatic retry.

Committed generations use bounded hazard-protected atomic publication, as specified
in [concurrency v1](spec/concurrency-v1.md) and [ADR 0003](adr/0003-cpp23-concurrency.md).
Readers pin immutable shared snapshots without the commit mutex; the single writer
authority still serializes persistence. Explicit consolidation can build independent
columns using a bounded per-database executor. Opt-in modes use this same executor
for eligible SELECT input materialization and for one consolidation batch across
tables. Native atomic metadata, shared-owner lifetime, blocking worker coordination
and storage I/O have separate progress contracts. Per-worker SPSC channels
transfer borrowed batch jobs. Persistence retains its serialized authority.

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
This limits the workers committed to a single batch while allowing independent
transactions to overlap. It does not provide a process-wide scheduler. Runtime
evaluation, sorting and numeric reductions keep their existing semantics until
separate models and native evidence justify parallel versions. See the
[parallel admission model](spec/models/parallel-engine-admission.md).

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
NEON and Metal are candidates for checked typed work under the platform and
native measurement gates. The current column segments store tagged `Value`
objects; the lexer already uses compile-time NEON on contiguous bytes.

The cost optimizer will require cardinalities and statistics for predicate and
projection pushdown, constant folding, join order, segment pruning, index choice
and parallel operators. Template specialization is a measured implementation
choice, not a substitute for a cost model or profiling.

## Scope and references to study

macOS, Linux and Windows are target operating systems. ARM64 and x86_64 are
instruction sets; each OS/ISA combination requires its own native evidence.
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
concentrated on the measured macOS baseline. Native qualification of Linux, Windows
and additional macOS architectures remains deferred until their campaigns exist.
A macOS foundation test run does not establish complete HTAP functionality or
future port equivalence.
