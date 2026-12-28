# Runtime architecture {#runtime_architecture}

@tableofcontents

The C++ application or CLI opens a @ref glifistore::Database "Database" in
its own process. Each instance publishes one immutable SQL generation,
serializes write commits and creates a worker pool on demand. A `:memory:`
open publishes an empty in-memory catalog. A file open owns the V3 main
file and its write-ahead log (WAL), then publishes a checked file-root
epoch. For a runnable example, see @ref usage_guide. For the architectural
derivations, implementation map and evidence, see @ref architecture_book.

@image html runtime.svg "The caller, its visible catalog, synchronous execution and write publication"

[Open diagram as SVG](runtime.svg)

## Call and transaction ownership {#runtime_call_ownership}

`Database::query()` pins one committed generation for the SELECT call.
`Database::execute()` owns a single-statement transaction and returns the
result after its implicit commit. An explicit @ref glifistore::Transaction
holds its starting generation across statements. It sees its accepted writes
through a private catalog in memory mode or a transaction-private paged
overlay in file mode. See @ref api_database for overloads.

An application can use one open database with distinct transactions on different
threads. Each transaction has one thread at a time. Moving or destroying a handle
requires its callers to stop using it. In file mode, a storage lock protects the
main file from a second live owner. The active transaction keeps a shared owner
of the database, so its lifetime can extend beyond the originating database handle.

## What the pin owns {#runtime_snapshot_pins}

A **generation** identifies one published view of the complete SQL catalog.
In memory mode its owner points to shared schemas, row deltas and optional
column bases. In file mode its root epoch identifies the committed V3 graph.
Untouched data can be shared across generations in both modes. A file
transaction retains its epoch across calls, so later commits cannot change
the data it reaches and reclamation must respect its pin. See
@ref database_schema for how ROW, COLUMN and HYBRID affect layout.

To take a pin, the reader checks database health, temporarily protects the
publication node with a hazard slot, confirms the pointer and acquires shared
ownership of the generation. Once that shared owner exists, the reader can return
the slot. The database uses 128 slots and at most 16 pointer validation attempts
per acquisition. Slot or retry exhaustion returns `busy`. Those bounds apply to
simultaneous acquisition attempts, so a transaction that already holds its pin
occupies no hazard slot. A second health check follows acquisition.

Snapshot acquisition uses the publication mechanism without taking the commit
mutex. A file-backed SELECT admits one of the database's bounded private
cache lanes and acquires shared file-gate ownership for checked reads and
retained proofs. The pinned epoch still determines visibility. A durable
writer holds a separate writer mutex throughout preparation, transport and
publication, and normally takes exclusive ownership of the file gate. Once
it has prepared a checked fresh-tail transfer or the specifically admitted
predecessor-RootSet reuse, the writer can temporarily release only the file
gate so readers of protected immutable roots can proceed. It reacquires the
gate before publishing the successor or terminal poison. Other reused,
reclaimed or Reserve-consuming coordinates retain exclusive transport.
Lock-free native atomic metadata is a condition of open. Allocations, shared
ownership, lane admission and query execution have their own progress
properties. See @ref book_verification for the nonintersection argument and
the retained native concurrency evidence.

### Follow three transactions through a commit

| Event | Published view | Transaction views |
| --- | --- | --- |
| Reader R and writers A and B begin. | Generation 20. | All three pin generation 20. |
| A updates `inventory`. B inserts into `audit` without reading `inventory`. | Generation 20. | Each writer sees its own successful change. R keeps its original view. |
| A commits. | Generation 21 contains A's `inventory` update. | B and R retain their pins to generation 20. |
| B commits. | Generation 22 includes A's update and B's insertion if B's observed `audit` table still matches its pin. | B becomes inactive. R still reads generation 20. |

B's result would change if it had also read `inventory`. Its later commit
detects the changed logical revision and returns `conflict`. A transaction
can observe up to 256 distinct table names. Table validation can reject
two writers even when they edit different rows. Eligible file-backed BIGINT
primary-key mutations can instead validate individual rows and observed
absences under the [bounded predicate rules](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-bounded-predicate-validation.md).
A read-only commit releases its snapshot without advancing the generation.

## Execute a statement against its view {#runtime_statement_execution}

1. **Parse.** The lexer and parser recognize statement structure and produce an
   owning syntax tree. One per-thread cache entry can retain repeated ASCII
   SQL of up to 1,024 bytes, or up to 2,048 bytes for an eligible positional
   INSERT with at most 512 parameters. Reuse requires an exact byte match.
   A caller can also @ref usage_prepared "prepare a statement" and retain
   its syntax independently of that cache.
2. **Observe and bind.** An explicit transaction records source table names before
   database-dependent evaluation. This includes underlying tables in derived
   sources and nested queries. The evaluator binds names, aliases, parameters and
   types against the call's visible catalog on every invocation.
3. **Evaluate.** SELECT reads the visible column base and delta. The executor
   chooses checked scan, probe and join strategies for the query shape and
   source owner. See
   @ref runtime_read_paths for eligible shapes and @ref api_sql for the
   frontend types.
4. **Return or stage.** SELECT completes an owning result or a separate page
   reader. An explicit mutation installs its changes privately only after the
   statement succeeds. A failed statement leaves earlier successful private
   writes available. An admitted table observation can still matter at a later
   commit. An eligible implicit V3 mutation can prepare and publish its own
   checked commit directly.

| Value or resource | Lifetime |
| --- | --- |
| SQL text and bound input views | The call borrows them synchronously. An owning syntax tree and any retained cache entry own the text they require. |
| JOIN operand | The evaluation frame retains a table borrow through its catalog pin, an owning row vector or a scoped private delta. Its row resolver lasts through that join stage. |
| Statement result | @ref glifistore::QueryResult owns the output independently of the catalog, transaction and database. |
| Statement page reader | @ref glifistore::QueryPages retains the completed result and immutable labels. Each successful pull owns that batch independently of the reader. |
| Batch callback and its input | The submitting call retains the batch and operands until all accepted callbacks acknowledge completion. |

### Physical read paths {#runtime_read_paths}

| Input and shape | Source and bounded state |
| --- | --- |
| Resident tables | Borrow rows and cells on demand. A checked key witness can narrow candidates through ordered or permuted ordinals, dense BIGINT lookup or an ordered column segment. Eligible exact aggregates use column bounds and validated summaries. |
| Eligible single-table file SELECT | Bind a checked cursor to the pinned epoch and fault in the reached directory, index and value pages. An index hit checks its row witness. A first TEXT miss can scan the directory to verify absence among live rows. |
| General file SELECT, including composite sources and a transaction overlay | Bind named sources to the pinned epoch or its private replacements. The relational executor can retain a small prefix in memory and page admitted row payload, group entries and sort candidates in private scratch. |
| Completed file result | A paged destination receives the admitted output. An owning result allocates the returned rows and values. Both respect the SQL shape, work and output limits. |

Eligible file SELECTs can reuse checked table metadata, TEXT absent-key
intervals, completed narrow BIGINT windows and completed `COUNT(*)`
cardinalities. Reuse depends on the admitted shape and identity, including
the exact retained epoch. Bindings and SQL checks still run for the current
parameters. The metadata witness settles the original request charge even
when it avoids physical reads. Unsupported shapes and missing or stale
witnesses use checked reads with their ordinary failure order. Inline TEXT
on eligible rows can borrow bytes until the result needs to own the value.
Each admitted lane may retain up to eight checked point-page images for an
exact binding and epoch. Verified ordered TEXT windows and bounded native
reads of up to eight contiguous overflow chunks reduce eligible physical
I/O while retaining the ordinary admission and diagnostic order.
[Cursor binding and TEXT witnesses](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-paged-table-read.md) ·
[BIGINT windows and aggregate replay](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-paged-ordered-and-aggregate-select.md)

A canonical dense BIGINT construction can establish a terminal `COUNT(*)`
and the coordinates of a short primary-key window on its acknowledged
native epoch. The window seeks once to the first directory entry, then
advances through the adjacent checked locators and their values. After
reopen, a complete eligible range scan can establish a separate observed
extent for later windows on that epoch. The checked row, visit, page and
SQL work allowances govern both strategies. The cursor allocates its
record-page reader when it first reaches a record locator.
[Directory traversal](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-row-cursor.md).

A JOIN can use a bounded range for an independent derived operand over a
strictly increasing BIGINT primary key. For an eligible two-sided interval,
the operand finds the endpoints and gathers matching rows in encounter
order. It accounts for the indexed search, matching rows and projections
against the statement work budget. Correlated operands and shapes with
residual filters use ordinary evaluation. See the [ordered join input model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/ordered-join-input-range.md).

## Admit parallel work {#runtime_parallel_work}

A database resolves @ref glifistore::DatabaseOptions "DatabaseOptions" when it
opens. `max_workers` counts the caller. Zero selects one to eight participants
from hardware concurrency, one is serial and explicit bounds of two through
a maximum of sixteen are admitted. This is a per-batch bound. Other database
instances and concurrent caller-side work have separate resource use.

A parallel route needs its option enabled, a supported operator shape, enough
work and available participants. By default, eligible predicate scans and exact
reductions use a threshold of 32,768 inspected rows. Direct fixed-width
projections use a threshold of 65,536 selected result cells. Smaller inputs
can use the caller without constructing a pool. Parallel row materialization
and catalog-wide scheduling for explicit consolidation are independent opt-ins.
See @ref glifistore::ParallelThresholds for the workload cutoffs.

The default scan switches govern eligible resident operations. File SELECTs
use their checked page readers and private staging under shared file
ownership. The admitted participant count also determines the number of
independent file SELECT lanes, with at most one reader per lane.
For an autocommit SELECT, `Database::query_with_admission` checks the
caller's stop token and monotonic deadline at admission. Opting in to
execution checks adds [cooperative withdrawal points](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/bounded-read-withdrawal.md)
during initial file contention, file scans and before successful delivery.
I/O and private operators can delay withdrawal.

On admitted parallel work, the caller borrows or lazily creates the database's executor
then tries one synchronous batch. Busy admission rejects before any callback
starts, allowing the operator's serial fallback. In an admitted batch, tasks
receive disjoint indices or output ranges. A callback failure requests
cancellation. Each accepted worker acknowledges its last access before the
caller consumes outputs, retries where the operator permits it or releases a
borrow. SQL operators consume their outputs in the order and with the work and
error rules of their serial contract. The committing caller orders file writes,
synchronizations and publication.

## Prepare, persist and publish writes {#runtime_write_publication}

A memory write commit holds the database's commit mutex. A durable writer
holds writer ownership and acquires exclusive ownership of the file gate
for preparation and publication. Both use the current generation and check
the transaction's observed table revisions when the starting view is stale.
Matching dependencies allow a transaction's written tables to be merged into
the latest catalog. In memory mode, if the original generation is still
current, a guard can reuse the private catalog and restore its
metadata on failure. In file mode the planner incorporates the written
tables into a V3 root, keeping the latest unchanged table roots. The commit
prepares its publication owner before persistence and publishes the new file
epoch after storage succeeds. A terminal outcome releases the transaction
context. Other owners can keep its former generation alive.

With the default `enable_automatic_group_commit` setting, compatible
overlapping file writers can share one durable publication. The explicit
`enable_group_commit` setting uses a fixed collection policy. Both admit
up to eight writers with at most 64 disjoint observed table and BIGINT key
pairs, including absent keys. A group containing a DELETE changes just one
row-backed table. The leader validates all dependencies against the current
owner before staging the union. Incompatible groups fall back to individual
commits in the captured order.
[Automatic admission](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-automatic-group-admission.md) ·
[Group commit model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-bounded-group-commit.md)

@image html commit.svg "Memory and file commit paths with checked outcomes"

[Open diagram as SVG](commit.svg)

| Outcome | What the caller can rely on |
| --- | --- |
| Statement error inside an active transaction | Earlier successful private statements remain available. No partial result from the failing statement is installed. |
| `conflict` at commit | The conflicting transaction becomes inactive and publishes nothing. A retry of the SQL starts with a new transaction. |
| Known pre-arm storage or commit-preparation rejection | The previously published generation remains current. An explicit transaction retains its private candidate for a checked retry or rollback. The implicit transaction from `Database::execute()` is scoped to the call. |
| Own commit returns `indeterminate` | The transaction becomes inactive, and the authority refuses later operations that observe its poisoned health. Close and reopen to reconcile the durable outcome before retrying the write. |
| Another operation observes an already poisoned authority | It reports `indeterminate`. An existing transaction keeps its context until rollback or destruction. Already executing work can finish under its prior checks. |
| Successful commit | A writer publishes once and releases its active context. A healthy read-only commit releases its context without write I/O. |

Explicit `Database::consolidate()` prepares a consolidated prefix for eligible
COLUMN and HYBRID tables with nonempty deltas, keeping existing pins valid.
The durable representation depends on segment admission. An admitted
row-backed placement can retain the exact previous schema, directory, index,
row and overflow references while advancing the prefix and table revision
under a checked placement witness. All prepared table changes use the same
transaction authority. When there are no eligible rows to consolidate, the
operation completes without a write generation.
[Retained row placement](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0076-v3-retained-row-placement.md)

An admitted incremental BIGINT consolidation can rewrite up to eight
dirty groups within the existing segment geometry while retaining every
qualified clean group and row version. The logical revision remains stable;
the new physical root preserves the older reader's pinned generation.
[Incremental column groups](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-incremental-column-groups.md)

### V3 file preparation

The `enable_cow_commit` mode admits a newly allocated contiguous
tail and writes a 160-byte metadata intent instead of materializing its
complete page images in the WAL. The intent binds both roots and the virtual
ordered frame checksum. The pager synchronizes the marker, the main-file
target and marker retirement in order. Checked recovery validates the
target or restores its exact predecessor before exposing a root. Public SQL
also enables the checked large fresh-tail policy at 4,096 logical frames.
The private staging owner can be released after its last checked physical
use, preserving the established synchronization and recovery sequence.
[COW intent model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-cow-intent.md)
[Consuming staged publication](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-consuming-staged-publication.md)

The commit planner prepares a new V3 root and shares the durable pages of
untouched tables. An eligible single-row UPDATE by unary BIGINT primary key
can write one replacement row page and copy the affected directory and
catalog paths while retaining the index. The checked inline delta-only path
admits tables of at most 32 columns with unchanged key and row identity.
An admitted fully consolidated nonnullable BIGINT table can retain its
segment and replace one directory position with a newer record. Eligible
inline TEXT point mutations use their own checked row and key witnesses.
Point DELETE has its own path for the tombstone and index repair.
[SQL point-update model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-sql-point-update.md)

An admitted positional BIGINT INSERT supplies native values to the same
private paged row owner used by the ordinary evaluator. Consolidation
can copy checked inline cell streams or native segment lanes into that
owner. Unary BIGINT key validation checks each reached frame and reads
the key cell for its strict encounter-order proof. The candidate extent,
canonical frame checks, key validation and rollback retain their shared
admission path.
[Private row owner](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-private-sql-rows.md) ·
[Private SQL transaction model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-private-paged-sql.md).

For large commits, the live writer sends bounded groups of WAL frame
prefixes and their borrowed page images. Scratch-backed commit and recovery
read actual WAL bytes in ordinary windows of at most four frames. An admitted
large staged plan may reuse one bounded 32-frame transport window. Within a window
they validate the destination of each image and combine consecutive
physical page IDs in one transfer. Gaps and window boundaries end the run.
Failure handling still applies the ordered valid prefix, and the durable
decision follows the same synchronization and anchor order.
[V3 transfer model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-bulk-commit-transfer.md)

## File open and recovery {#runtime_file_open}

The file owner checks V3 admission before accessing the WAL, then applies
complete redo when needed. SQL open validates the selected catalog's names,
descriptors and schemas and publishes the epoch. A later SELECT checks the
index, row and column pages it needs. A successful open can precede a
checked error on an unread descendant. For an admitted existing empty WAL,
the file synchronization can be deferred until the first otherwise admitted
commit, before the WAL is modified or armed. Directory synchronization
remains part of open. Failure to settle the deferred obligation is a
definite rejection with a healthy owner and pending obligation for retry.
Operations that need resident SQL owners for a table can decode eligible
inline `BIGINT NOT NULL` rows into
native integers or materialize consolidated columns in bounded tiles.
See @ref storage_format for recovery outcomes.
[Packed recovery model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-packed-sql-recovery.md)

The native observations distinguish clean reopen, first reads, repeated
reads and WAL application. The campaigns record their input shapes,
checks and measured bounds.
[File read reuse measurements](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-binding-reuse-2026-12-15/README.md) ·
[WAL and clean reopen measurements](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-wal-apply-2026-12-15/README.md)

## Find the implementation

| Area | Source and contract |
| --- | --- |
| Transaction ownership | [Database implementation](https://github.com/gipidevdor/GlifiStore/blob/main/src/core/database.cpp) · [Concurrent table writers](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/concurrent-table-writers.md) |
| Catalog publication | @ref api_concurrency · [Snapshot and concurrency contract](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/concurrency-v1.md) |
| SQL binding and evaluation | @ref api_sql · [Executor](https://github.com/gipidevdor/GlifiStore/blob/main/src/execution/executor.cpp) |
| Worker scheduling | [Parallel executor](https://github.com/gipidevdor/GlifiStore/blob/main/src/concurrency/parallel_executor.cpp) · [Default admission model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/default-parallel-admission.md) |
| File ownership | [V3 file owner](https://github.com/gipidevdor/GlifiStore/blob/main/src/storage/paged/file.cpp) · [V3 catalog publication model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-sql-catalog-publication.md) |
