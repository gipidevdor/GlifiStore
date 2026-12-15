# Final paged HTAP integration

- Status [P] target design and acceptance obligations
- Requirement GFS-FINAL-PAGED-HTAP-001
- Decision [ADR 0024](../adr/0024-final-paged-htap.md)
- Contracts [Storage v3](storage-v3.md), [operational model](models/final-paged-htap.md), [SQL conformance](sql-conformance.md) and [capacity targets](capacity-performance-targets.md)

The [durable SQL read model](models/v3-durable-sql-snapshots.md) describes
the implemented read path across committed generations. A
[BIGINT segment](models/v3-durable-column-segments.md) provides physical
column ownership for the supported domain. V3 also provides
[private paged writes](models/v3-private-paged-sql.md),
[explicit reclamation](models/v3-page-reclamation.md), and a
[reader for completed result pages](models/v3-paged-statement-results.md).
The [implementation map](../architecture.md) records current paths and the
[integration gates](../roadmap.md#final-integration-gates) track the remaining
acceptance obligations.

## Binding and planning

Bind each statement against its transaction's pinned catalog. Binding resolves
table and column identifiers, SQL types, parameters, collations and result
metadata. Bound expressions and plans retain the schema and comparison versions
that justify their operators. A reusable plan is admitted under a later catalog
only after checking those dependencies. The selected SQL:2023 rules and the
existing client contract govern binding and diagnostics.

A portable logical plan supplies the scalar reference. Physical operators can
choose a row, column, point or range source and combine filters, projection,
aggregation, sorting and grouping. Planning has explicit candidate and memory
budgets. When several plans are admissible, the cost model uses pinned
statistics and resource limits, with deterministic tie selection. Statistics
can estimate cost. Skipping data requires a separate proof from the transaction's
visibility, predicates and checked bounds. An unsupported or uncertain physical
route uses the conservative operator for that statement shape.

All backends carry the bound SQL domains and evaluate the same expressions and
NULL rules. A transformation preserves required expression failures, binding
before zero `FETCH`, result metadata and ordering. For example, an ordered
compatibility query evaluates projections required by its existing contract
even when a final window discards some rows. Compare an unordered result as a
multiset and a total `ORDER BY` as a sequence. Internal tie breaking can use
`RowId` where the SQL order leaves ties unspecified.

## Row identity and indexes

The catalog issues monotonically increasing 64-bit `TableId` values. Each
table descriptor issues its own monotonically increasing 64-bit `RowId`
values. Durable counters advance with the same commit as new identities.
Exhaustion rejects before WAL arm. The table row directory in
the pinned root resolves `(TableId, RowId)` to the visible row version, together
with its physical placement or tombstone. `RowId` survives an update, a move or a
consolidation. A record page and slot identify one physical placement while its
owner remains live. They never supply a SQL row identity.

An index descriptor pins the key schema, comparator version, collation and root.
Decode typed little-endian keys using the same checked comparator for leaf order,
branch fences, split, merge, uniqueness and range tests. Simple BIGINT ranges
use signed numeric order. For mixed domains or collation-sensitive operations,
index admission requires exact agreement between the SQL comparison and the
index comparison over the admitted operand domain. NULL markers and equivalence
classes follow the bound operator and constraint contract. `RowId` breaks ties
between equal keys in nonunique indexes. Constraint checks use SQL equality and
apply the selected uniqueness rule before that physical tie breaker.

Each key role declares the encoded length its node can hold. Larger keys need
an admitted comparator over immutable overflow chunks. Until that comparator
is available for a domain, reject index admission for keys of that shape.
An admitted index always compares the SQL key in full.

A point or range probe returns candidate identities. Resolve them in the same
pinned row directory and apply any residual predicate there. Plan `ORDER BY`
delivery from an index only when direction, collation, NULL placement, key
sequence and expression obligations match. Range cursors derive successors
from a height-bounded ancestor stack at the pinned root, so they stay within its
tree after copy-on-write path changes. The transactional writer validates
uniqueness and updates records, row directory and index roots together.

## Physical row and column owners

A row page carries inline typed cells or overflow descriptors. An overflow
descriptor includes an exact 64-bit logical extent, its type and a checked
chunk-index root. Fixed-size chunks use increasing ordinals with a checked
final extent. The owning table, row and column govern the lifetime. Sharing
immutable value bytes across versions of that same owner requires explicit
references. The last current reference retires the value's pages under the
same root and WAL. Column projection can fetch just the chunks it consumes
within the query's memory limit.

The segment manifest describes immutable segments, schema versions and
row counts. A segment owns a stable ordinal-to-RowId mapping and per-column
directories of typed blocks. The physical coordinate in a row-directory
entry carries segment identity and ordinal. Each column block validates its
admitted extent, validity bits, codec and decoded count before evaluation.
Per-segment statistics belong to the same immutable owner. Record pages,
segment blocks, indexes and overflow chunks share the same checked page
envelope and allocation authority.

## Snapshot and hybrid scans

`ROW`, `COLUMN` and `HYBRID` select physical placement under the same catalog.
A committed row version has one authoritative owner in each snapshot. Its
directory entry identifies a row record, an immutable segment position, or a
tombstone. Private mutations extend a transaction's view until they are
published or discarded. The first paged writer validates observed table
revisions and commits through the existing serialized authority. Finer row and
absence validation is a separate transition upgrade, including uniqueness and
range dependencies where the isolation contract requires them.

Row operators can visit record pages through the directory. Column operators
project needed columns from immutable segments. A hybrid scan checks segment
identities against the generation's directory, masks replaced or deleted
versions and adds the visible rows whose authoritative owner is the delta. A
published selection bitmap can accelerate this test when it is verified for
the same manifest and directory generation. The scan invariant is one emitted
visible version per qualifying `RowId`. A predicate that reads an overflow
value retains the same snapshot for all chunks.

Consolidation pins the source root and builds replacement segments and their
directory and visibility metadata privately. Before committing it validates
the logical table revisions and the exact source manifest, directory and layout
identities against the writer's current root. On success, one
WAL publication swaps the manifest and associated ownership entries. Before
that event existing scans see the old owners. Older pinned scans continue
using those owners until retirement permits reclaiming their pages. A conflict
discards the private plan. Background scheduling and adaptive placement require
separate stability, accounting and cancellation evidence.

## Pull execution and resource limits

Physical operators produce bounded batches of typed columns, a validity
bitmap where required, stable row identities and optional selection ordinals.
The operator chain retains the pinned transaction view and keeps page and batch
borrows within their owning step. Batch admission uses both row and active-byte
limits, including decoded input, projections, selections, pins and temporary
buffers. Very wide rows may require partial column acquisition. Oversized
values use snapshot-owned overflow references read in checked bounded chunks.
Chunk exhaustion, invalid length, stale ownership, cancellation and I/O errors
have explicit terminal outcomes. Public results carry owners or scoped handles
with a documented close boundary. Cached page memory stays private to the
engine.

The target preserves the existing owning query API. It collects batches
under its admitted result limits and returns the complete result or an
error. A future query-execution cursor can deliver earlier batches before
a later evaluation error. The current `QueryPages` reader only pulls from
completed statement output and can report failures during private result
delivery. End-of-stream,
error, cancellation and close release operator state, spill resources and pins
under the cursor's lifetime contract. An in-flight I/O or native batch keeps
its ticket until it no longer reads borrowed memory. Cancellation cannot make
that memory reusable early.

Sorting, grouping and subsequent blocking operators reserve their working-set
memory or use bounded, temporary spill runs. Periodic merge steps charge open
files, scratch bytes and I/O against configurable limits. Failure or close
cleans up the runs. Scratch data supplies no catalog, WAL or recovery state.
Statement resource accounting defines deterministic charges for admitted
logical operator steps and separate budgets for physical buffers, page work
and spill. The existing owning API retains its work/error contract in its
admitted envelope. Any change to observable limits or error precedence needs
its own reviewed transition and compatibility evidence.

## Native operators

The CPU owns binding, visibility, publication, integer and floating arithmetic
semantics and error decisions across admitted Apple targets. Portable scalar operators
supply an independently checked reference. Apple arm64 NEON kernels can scan
admitted typed vectors and bitmaps, including exact tail masks, inside the
[platform boundary](models/platform-boundary.md). Native predicates and
reductions preserve comparison, NULL, overflow and reduction-order rules.
Selectivity and NULL patterns belong in measurement fixtures. Correctness
cannot depend on one measured branch distribution.

An optional Metal operator receives pure immutable batches from the fixed
snapshot after visibility and shape checks. Resource admission includes host
and device memory, page pins and in-flight work. Device output stays private
until successful completion and bounds validation. An admitted fallback can
replay the whole failed batch on the CPU against the same inputs before making
its results visible. Completion or cancellation cannot release or reuse an
input or output buffer before the device finishes using it. Point navigation,
record mutation and WAL remain CPU work. Promote native implementations only
after scalar equivalence and end-to-end measurements that include setup,
packing, submission, wait, readback and peak resource use. [macOS optimization](../development/macos-optimization.md)

## Compatibility and acceptance

The final live catalog uses storage v3 and its single commit authority.
The [SQL file admission model](models/v3-sql-file-admission.md) requires
rejecting earlier envelopes before the runtime opens their WAL. Fresh
installation preserves the destination namespace on a definite failure.
An ambiguous install or parent sync returns `indeterminate` and requires
inspecting the destination before retry. Wire and publication follow
[storage v3](storage-v3.md).

| Obligation | Required witness |
| --- | --- |
| File admission and read-on-demand | Create, reopen and recover V3 files. Reject earlier envelopes with the main and WAL intact. Open and probe a paged dataset with a working set smaller than the data. Record actual I/O, allocation and pinned-byte evidence. |
| Row and index path | Exact point hits and misses, signed ranges, mixed-domain fallback, duplicates, NULL and collation handling. Compare against the scalar reference and exercise bounds, forward and reverse traversal, root growth and shrinkage, and multi-level split and merge. |
| Transaction and recovery | Verify old and private readers, disjoint and conflicting writers, uniqueness races, reclamation with pinned snapshots, and fault recovery to the selected root. Check dirty-page counts, allocation and scratch failure and exact old or target outcomes under reviewed fault assumptions. |
| Hybrid visibility and streaming | Compare ROW, COLUMN and HYBRID for updates, deletes and scans before, during and after consolidation. Check unique visible identities, large values, wide projection, external sort/group, early close, terminal errors, quota or disk-full rejection and scratch cleanup. |
| Backend and performance admission | Compare complete scalar, SIMD and eligible Metal results and errors, including NULL, tails, overflow, collation and ordering. Use paired native runs over declared cold and warm workloads with fixed semantics and isolation. Record latency distributions, I/O, syncs and memory. Apply parity and stretch criteria per workload. |

The above-RAM campaign and representational boundary tests answer different
questions. Measure practical envelopes under explicit resource policies and
verify checked arithmetic at theoretical limits. Keep capacity and performance
claims scoped to the recorded environment and workload.
