# Runtime architecture {#runtime_architecture}

@tableofcontents

The C++ application or CLI opens a @ref glifistore::Database "Database" in
its own process. Each instance owns the current immutable catalog, serializes
write commits and creates a worker pool on demand. A `:memory:` open starts
with an empty catalog. A file open owns the V3 main file and its redo
write-ahead log (WAL). For a runnable example, see @ref usage_guide.

@image html runtime.svg "The caller, its visible catalog, synchronous execution and write publication"

[Open diagram as SVG](runtime.svg)

## Call and transaction ownership {#runtime_call_ownership}

`Database::query()` pins one committed generation for the SELECT call.
`Database::execute()` owns a single-statement transaction and returns the
result after its implicit commit. An explicit @ref glifistore::Transaction
holds its starting generation across statements and keeps accepted writes in
a private working catalog until commit. See @ref api_database for overloads.

An application can use one open database with distinct transactions on different
threads. Each transaction has one thread at a time. Moving or destroying a handle
requires its callers to stop using it. In file mode, a storage lock protects the
main file from a second live owner. The active transaction keeps a shared owner
of the database, so its lifetime can extend beyond the originating database handle.

## What the pin owns {#runtime_snapshot_pins}

A **generation** identifies a complete published catalog. The catalog maps table
names to immutable schemas, delta rows and, where present, column bases. The
current catalog and readers that pinned older catalogs can share unchanged
backing data. See @ref database_schema for these owners and how ROW, COLUMN
and HYBRID affect layout.

To take a pin, the reader checks database health, temporarily protects the
publication node with a hazard slot, confirms the pointer and acquires shared
ownership of its catalog. Once that shared owner exists, the reader can return
the slot. The database uses 128 slots and at most 16 pointer validation attempts
per acquisition. Slot or retry exhaustion returns `busy`. Those bounds apply to
simultaneous acquisition attempts, so a transaction that already holds its pin
occupies no hazard slot. A second health check follows acquisition.

An ordinary reader pins without taking the commit mutex. A writer can be
synchronizing its file while a reader acquires the previous generation. New
readers see the new generation after the publication pointer changes. An
existing reader still sees the generation it pinned. Lock-free native atomic
metadata is a condition of open. Allocations, shared ownership and query execution
have their own progress properties.

### Follow three transactions through a commit

| Event | Published view | Transaction views |
| --- | --- | --- |
| Reader R and writers A and B begin. | Generation 20. | All three pin generation 20. |
| A updates `inventory`. B inserts into `audit` without reading `inventory`. | Generation 20. | Each writer sees its own successful change. R keeps its original view. |
| A commits. | Generation 21 contains A's `inventory` update. | B and R retain their pins to generation 20. |
| B commits. | Generation 22 includes A's update and B's insertion if B's observed `audit` table still matches its pin. | B becomes inactive. R still reads generation 20. |

B's result would change if it had also read `inventory`. Its later commit
detects the changed table revision and returns `conflict`. Dependencies are table
names, existence and table revisions. A transaction can observe up to 256
distinct table names. Writing two different rows of one changed table can
conflict. A read-only commit completes without validating a write set or
incrementing the generation.

## Execute a statement against its view {#runtime_statement_execution}

1. **Parse.** The lexer and parser recognize statement structure and produce an
   owning syntax tree. One per-thread cache entry can retain repeated ASCII
   SQL of up to 1,024 bytes, or up to 2,048 bytes for an eligible positional
   INSERT with at most 512 parameters. Reuse requires an exact byte match.
2. **Observe and bind.** An explicit transaction records source table names before
   database-dependent evaluation. This includes underlying tables in derived
   sources and nested queries. The evaluator binds names, aliases, parameters and
   types against the call's visible catalog on every invocation.
3. **Evaluate.** SELECT reads the visible column base and delta. The executor
   chooses checked scan, probe and join strategies during evaluation. See
   @ref runtime_read_paths for eligible shapes and @ref api_sql for the
   frontend types.
4. **Return or stage.** SELECT returns owning result rows. A mutation prepares its
   changes and installs them in the transaction's private catalog only after the
   statement succeeds. A failed statement leaves earlier successful private writes
   available. An admitted table observation can still matter at a later commit.

| Value or resource | Lifetime |
| --- | --- |
| SQL text and bound input views | The call borrows them synchronously. An owning syntax tree and any retained cache entry own the text they require. |
| JOIN operand | The evaluation frame retains a table borrow through its catalog pin, an owning row vector or a scoped private delta. Its row resolver lasts through that join stage. |
| Statement result | @ref glifistore::QueryResult owns the output independently of the catalog, transaction and database. |
| Batch callback and its input | The submitting call retains the batch and operands until all accepted callbacks acknowledge completion. |

### Physical read paths {#runtime_read_paths}

The ordinary path borrows SQL rows and resolves cells on demand. A checked
primary-key witness can narrow the candidates through ordered or permuted key
ordinals, dense BIGINT lookup, or an ordered consolidated segment. Eligible
exact aggregates can use column bounds and validated summaries.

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

On eligible work, the caller borrows or lazily creates the database's executor
then tries one synchronous batch. Busy admission rejects before any callback
starts, allowing the operator's serial fallback. In an admitted batch, tasks
receive disjoint indices or output ranges. A callback failure requests
cancellation. Each accepted worker acknowledges its last access before the
caller consumes outputs, retries where the operator permits it or releases a
borrow. SQL operators consume their outputs in the order and with the work and
error rules of their serial contract. The committing caller orders file writes,
synchronizations and publication.

## Prepare, persist and publish writes {#runtime_write_publication}

A write commit holds the database's commit mutex. If the starting generation is
still current, it can reuse the private catalog under a guard that restores
metadata on failure. Otherwise it compares the observed tables against the
latest catalog, then merges only the transaction's written tables if dependencies
still match. It checks the resulting candidate and prepares the publication node
before entering persistence. In memory mode it can publish directly. In file
mode it publishes after storage succeeds. A terminal outcome releases the active
transaction context. Other owners can keep its former generation alive.

@image html commit.svg "Successful write commit with memory and file paths"

[Open diagram as SVG](commit.svg)

| Outcome | What the caller can rely on |
| --- | --- |
| Statement error inside an active transaction | Earlier successful private statements remain available. No partial result from the failing statement is installed. |
| `conflict` at commit | The conflicting transaction becomes inactive and publishes nothing. A retry of the SQL starts with a new transaction. |
| Known pre-arm storage or commit-preparation rejection | The previously published generation remains current. An explicit transaction retains its private candidate for a checked retry or rollback. The implicit transaction from `Database::execute()` is scoped to the call. |
| Own commit returns `indeterminate` | The transaction becomes inactive, and the authority refuses later operations that observe its poisoned health. Close and reopen to reconcile the durable outcome before retrying the write. |
| Another operation observes an already poisoned authority | It reports `indeterminate`. An existing transaction keeps its context until rollback or destruction. Already executing work can finish under its prior checks. |
| Successful commit | A writer publishes once and releases its active context. A healthy read-only commit releases its context without write I/O. |

Explicit `Database::consolidate()` rebuilds the column base of eligible COLUMN
and HYBRID tables with nonempty deltas, keeping existing pins valid. It installs
all prepared table changes through the same transaction authority. When there
are no eligible rows to consolidate, it completes without a write generation.

### V3 file preparation

The commit planner prepares a new V3 root and shares the durable pages of
untouched tables. An eligible single-row UPDATE by unary BIGINT primary key
can write one replacement row page and copy the affected directory and
catalog paths while retaining the index. This requires a delta-only table
of at most 32 columns, unchanged key and row identity, and inline old and
new records. Eligible point DELETE has its own path for the tombstone and
index repair.
[SQL point-update model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-sql-point-update.md)

For large commits, the live writer sends bounded groups of WAL frame
prefixes and their borrowed page images, then coalesces adjacent main-file
writes. The durable decision still follows the V3 synchronization and
anchor order. [V3 transfer model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-bulk-commit-transfer.md)

## File open and recovery {#runtime_file_open}

The file owner checks V3 admission before accessing the WAL, then applies
complete redo when needed. SQL open walks the selected catalog and rebuilds
each table's checked key and row owners before exposing the database.
Eligible inline rows whose columns are all `BIGINT NOT NULL` decode into
native integers. The packed route assembles consolidated columns in bounded
tiles. Other rows use the ordinary typed decoder.
[Packed recovery model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-packed-sql-recovery.md)

Subsequent SQL queries use the resident catalog. The @ref storage_format
guide describes the file pair and recovery outcomes. The
[native V3 measurements](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-storage-gaps-local-2026-12-12/README.md)
time SQL reopen separately from the first query.

## Find the implementation

| Area | Source and contract |
| --- | --- |
| Transaction ownership | [Database implementation](https://github.com/gipidevdor/GlifiStore/blob/main/src/core/database.cpp) · [Concurrent table writers](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/concurrent-table-writers.md) |
| Catalog publication | @ref api_concurrency · [Snapshot and concurrency contract](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/concurrency-v1.md) |
| SQL binding and evaluation | @ref api_sql · [Executor](https://github.com/gipidevdor/GlifiStore/blob/main/src/execution/executor.cpp) |
| Worker scheduling | [Parallel executor](https://github.com/gipidevdor/GlifiStore/blob/main/src/concurrency/parallel_executor.cpp) · [Default admission model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/default-parallel-admission.md) |
| File ownership | [V3 file owner](https://github.com/gipidevdor/GlifiStore/blob/main/src/storage/paged/file.cpp) · [V3 catalog publication model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-sql-catalog-publication.md) |
