# C++ API and transaction semantics v1

This specification covers the embedded C++23 API, its executable SQL subset and
the V3 file-backed execution paths. See the [SQL:2023 conformance plan](sql-conformance.md)
for the selected standard and the remaining qualification work.

## Statement entry points

| API on `Database` and `Transaction` | Admitted operation | Result |
| --- | --- | --- |
| `query` | One SELECT | Owning column labels and rows in a `QueryResult` |
| `execute` | One admitted SQL statement | Owning SELECT result or the mutation's affected-row count in a `QueryResult` |
| `query_pages` | One SELECT | Move-only `QueryPages` for the completed statement |
| `execute_pages` | One admitted SQL statement | The same page reader for a SELECT. A successful mutation has an affected-row count and an empty stream. |

`Database` uses a committed snapshot and commits mutations on the implicit
transaction before returning success. `Transaction` uses its pinned view plus
earlier successful statements and makes mutations visible to other callers at
explicit commit. A valid mutation sent through either query method returns
`invalid_argument`. See [snapshots and commits](#snapshots-and-commits).

## Ownership and failures

The public include is `<glifistore/database.hpp>` and the namespace is `glifistore`.
Fallible operations return `Result<T>` (`std::expected<T, Error>`). Result rows own
their values independently of the SQL input, transaction and database. Ordinary
C++ allocation exceptions can still propagate from operations outside the
documented error handlers.

For a SQL error, include `<glifistore/sql/diagnostics.hpp>` and use
`sql::sqlstate(result.error().code)`. The returned optional contains
`42601` for syntax and `0A000` for explicit unsupported features. It is
empty for the remaining categories. Preserve the native code, position and
transaction outcome for recovery and application decisions. The
[diagnostic model](models/sql-diagnostic-state.md) defines this boundary.

`Row::get<T>(index)` returns `Result<std::reference_wrapper<const T>>`, without
copying the stored value. An invalid index or mismatched type returns
`invalid_argument`; the accessor performs no conversion. Supported types are the
exact Value alternatives: `std::monostate` for SQL NULL, `std::int64_t`, `double`,
`std::string`, `bool`, `Date`, `Timestamp`, `Decimal`, `Time`, `TimeWithZone`,
`TimestampWithZone`, `YearMonthInterval` and `DayTimeInterval`.

After checking the Result, `cell->get()` accesses the borrowed const value. This
reference stays valid only while the owning row/value remains alive and unchanged
at the same location. Row/value mutation, relocation or destruction can invalidate
it. A reference wrapper does not extend a row or result lifetime; retain the owning
QueryResult before retaining a reference obtained from it.

`QueryPages` owns the labels and result storage after the database or transaction
is released. `columns()` borrows the labels while that reader owns them. Each
`next()` produces an owned batch of up to 256 rows under a 2 MiB logical payload
budget. An admitted row above that budget is returned alone. A successful empty
optional means end of stream. A failed pull keeps the current position. Calls
on the reader are confined to one thread.

Statement binding, evaluation and global result limits settle before the page
reader is returned. A file-backed SELECT can stage its output in checked
private storage and transfer a bounded batch at a time. An in-memory query
keeps its result in memory. A later pull can fail during transfer even after
the statement and earlier pulls succeeded. `OFFSET` and `FETCH` establish the SQL
window independently of the API's batch boundaries.

If you need just ten rows, use `FETCH FIRST 10 ROWS ONLY` to limit the SQL
result. A single pull from `query_pages` reads a batch of the completed result.
A completed reader holds its output independently of file access. Pausing
between pulls leaves the SELECT lane free. An explicit transaction that
remains active separately retains its own snapshot.
[Paged statement results](models/v3-paged-statement-results.md)

Use `Error::code` for programmatic handling and `Error::message` for display.
A supplied `offset` is a zero-based byte position. `limit` covers capacity,
work or handled allocation exhaustion. `busy` can indicate file locking
or bounded concurrent resource admission. `io` reports a failed storage
operation and `corruption` reports failed integrity or format checks.
`conflict` at commit closes the rejected optimistic write transaction.
An existing backup name detected at preflight returns `conflict` and
leaves transactions alone.
For an `indeterminate` source publication, release all handles on that
owner, reopen the same pair and reconcile before retrying. An uncertain
backup installation concerns the destination. Follow the
[reconciliation procedure](#restore-drill-and-reconciliation) for the
affected pair. See [the complete error codes](../../include/glifistore/error.hpp).

Allocation exhaustion during open, transaction creation, statement evaluation or
the private merge of disjoint writes returns `limit`. Statement rejection keeps
earlier private writes. A merge rejected for resource exhaustion keeps the
transaction active for retry or rollback. The diagnostic may be empty when
memory for it is unavailable.
Once the authority observes an indeterminate commit, its reopen requirement
keeps the `indeterminate` code even when memory is exhausted.

A mutation may return `limit` as soon as the remaining statement cannot fit the
admitted catalog. An INSERT checks its target cell count after column and row
admission and before allocating its VALUES rows. An UPDATE checks the bytes of
retained TEXT replacements in evaluation order and stops when those bytes alone
exceed the snapshot limit. Rejection preserves preceding successful statements.
[Mutation staging model](models/borrowed-select-input.md#private-mutation-staging-bounds-i)

A database file has a single live owning handle/process through the storage lock.
Applications needing concurrent work share one open database and use distinct
transactions. Transactions themselves are thread-confined unless documented otherwise.
The same handle must not be moved or destroyed concurrently with its use. Shared
database state and immutable snapshots retain their own lifetimes across distinct
transaction operations. See [concurrency v1](concurrency-v1.md) for exact ownership,
resource and progress bounds.

Database filenames conventionally use `.gsdb`; the separate WAL appends `.wal`.
Copy or move the main and WAL together after all owners and transactions
release the file. An unequal alternating-anchor pair requires its existing
WAL sidecar, including an empty WAL, to reopen.

The active persistence container is [V3](storage-v3.md). A commit
publishes the transaction's changed table roots together through one WAL.
An existing main without a valid V3 anchor returns `corruption` before
opening its WAL. Its bytes and any existing WAL bytes are preserved.
See the [SQL publication model](models/v3-public-sql-publication.md).
`:memory:` opens an independent nonpersistent database. File extension alone is not
authority: the versioned file magic and checksums determine whether a file is valid.

## Operational verification, backup and restore

Use a healthy, uniquely locked file database for the following operations.
Each takes the writer and exclusive file gate for the audit. Keep other work short and
reserve an explicit maintenance window. Both commands inspect the current
committed generation. A private transaction's edits belong to that transaction
until acknowledged. An earlier reader retains its own view. In-memory owners
return `unsupported`.

- `Database::check_integrity()` verifies the reachable owner graph, restores
  the typed SQL catalog into private memory and checks primary key coverage.
  It performs no checkpoint. Budget or allocation failure means incomplete
  verification. This potentially expensive operation can reconstruct all live
  rows. The [current-content model](models/v3-current-content-verification.md)
  details the graph and recovery bounds. An inactive log, stale unreachable
  versions and future replay after media damage lie outside the live check.
- `Database::backup_to(path)` first runs those checks and may settle redo
  on the source. Supply an unused main filename in a stable private directory
  with room for its entire logical size. Reserve the appended `.tmp` and
  `.wal` names too. Keep exclusive control over the directory and all aliases
  until return. Existing entries are refused. The target duplicates the
  identity, historical bytes including deleted content, and physical high
  water. Protect it as sensitive data. It has its own empty WAL. The copy
  includes every acknowledged group before the protected snapshot. Verification
  rereads both files before [exclusive installation](models/v3-verified-backup.md).
  After the source checkpoint and pair checks, snapshot readers may run
  during copying, comparison and installation under ordinary admission limits.
  Writers wait until the entire backup finishes.

### First operations on a reopened owner

Opening remains lazy. For a service that can schedule verification before
admitting requests, explicitly run the check once on its newly opened file
and inspect the result. A successful verification can retain canonical
catalog accounting and up to four fully checked inline BIGINT composite
relations in that owner. This allows a first eligible terminal negative
point lookup to charge the prior proof after the ordinary index probe and
a compatible private UPDATE or DELETE to verify just its affected relation
paths. Only complete checks with the exact logical obligations can supply
this [admission](models/v3-current-content-verification.md). A first request
with no such evidence can still walk all live rows. Include the audit's full
elapsed time, memory and gate occupancy when planning startup. Its CPU and
I/O can exceed the cost of a single cold miss. It is an explicit choice
for a workload that also needs integrity assurance.

For a backup, calling `backup_to` alone already audits its source. Ordinary DML invalidates
evidence for the former owner. A successful [physical reclamation](models/v3-page-reclamation.md)
can preserve matching current accounting and completed negative observations
on an unchanged catalog. A close, recovery reopen or independent copy needs
fresh evidence. Private changes, unsupported shapes, exhausted cache space
and tighter logical budgets retain the original checked paths.

### Restore drill and reconciliation

1. Place an application operation identifier in a primary key column. In the
   same transaction as the intended edits, store that unique identifier
   and enough immutable input or result information to detect a reused ID.
   Retain it until all possible retries have been reconciled.
2. On an uncertain source commit, retire the owner and every dependent
   handle. Preserve both files together. Open the complete working pair
   through the normal owner so recovery can settle the log. On failure
   preserve the evidence and stop. Never discard the WAL to resolve a
   mismatch. Verify integrity and look up the operation and its expected
   payload before retrying. A matching committed record settles the
   database change. On verified absence retry the complete transaction with
   the same identifier. A different payload requires explicit reconciliation.
   This boundary does not include unrelated external side effects.
3. For an interrupted backup, quarantine the target pair, any private stage
   and any isolated empty WAL. The error code alone does not identify which
   pair is uncertain. If a new source health check such as `begin_transaction()`
   returns `indeterminate`, follow the source procedure first. Release any
   transaction retained by the check. A failed destination directory sync may leave
   a complete target while the source remains healthy. Preserve the target
   and validate a separate working copy of the complete pair as in step 4.
   Use another fresh path for a new attempt.
4. To restore, keep the backup pair immutable. With that pair closed, copy
   both names to a fresh, private working directory, preserving adjacency
   and the exact WAL suffix. Check both files exist before calling the
   creating open API. Open the working pair, run `check_integrity()`, verify
   the expected application marker, schema and critical queries, close, then
   repeat the open and queries. Switch callers only after those checks.
   Preserve the earlier deployment until rollback and reconciliation close.
5. Existing V3 pairs use the same opener and need no physical conversion.
   For an incompatible source, export through a reader that understands
   that source, validate typed rows and keys in a freshly built V3 owner,
   then repeat the independent restore drill. Extension changes cannot
   authorize old bytes. Keep the original with its own sidecar throughout.

See [ADR 0109](../adr/0109-v3-verified-file-backup.md) for publication and
reversal. Native fault tests exercise interrupted transfers and reopens.
Hardware power loss and filesystem qualification remain open.

## Parameter binding

`execute` accepts typed scalar arguments or a range convertible to
`std::span<const Value>`, including `vector<Value>`, arrays and mutable/const spans.
`query`, `query_pages` and `execute_pages` accept the span form.
The `execute` variadic overload is constrained to supported
scalar types so it cannot capture an entire parameter range as one value.
When `execute` receives a single `Value` lvalue, it borrows that cell until
the call completes. Keep the lvalue alive and unchanged during execution.
Exact decimal, calendar, clock and interval types retain their identities when
passed directly to `execute` or placed in a `Value` span for `query`.

Signed integer parameters map to BIGINT. Unsigned integers map to BIGINT only when
they fit in `int64_t`; larger values return `invalid_argument`, without Boolean
conversion or truncation. Boolean arguments remain Boolean. Floating arguments map
to DOUBLE and non-finite values are rejected by execution. Text parameters are
bounded to 1 MiB. Null C string pointers and `nullptr` bind SQL NULL. A non-null
pointer must designate valid null-terminated storage accessible through the
bounded scan. A character array is scanned only within its known extent and
the byte limit plus one. An array within the limit without a terminator returns
`invalid_argument`. An unterminated prefix beyond the limit returns `limit`.
Use an explicit `string_view` for TEXT with a provided byte length. A binding
error leaves the statement unapplied.

For a typed argument convertible to `std::string_view`, the variadic adapter
uses that view as TEXT. String lvalues are checked before copying and string
rvalues can transfer their storage after checking the byte limit.
The variadic adapter also checks TEXT inside a `Value` before copying that
cell. This check occurs in argument order before the statement starts and can
precede SQL syntax checks. A moved `Value` and cells borrowed through a span
retain the statement's ordinary validation order.

SQL parameter validation returns `invalid_argument` if a caller-supplied
`Value` has no active alternative after an exception. An active `monostate`
represents SQL NULL.
Allocation failure during variadic binding returns `limit`. Another exception
from a user conversion returns `execution` before the statement runs. If
allocating the error message fails, the adapter returns the same code with an
empty message. Earlier arguments passed by move can already have transferred
their storage.

### Preparation and reuse

`Database::prepare(sql)` parses one bounded statement and returns an owned
`PreparedStatement`. The handle retains no database lock or catalog snapshot.
C++ callers can share const copies across threads and pass the program to
`execute`, `query`, `execute_pages` or `query_pages` on any live database or
transaction. The same positional span and typed `execute` overloads apply.

```cpp
auto point = db.prepare("SELECT amount FROM ledger WHERE id = ?");
if (!point) {
    return std::unexpected(std::move(point.error()));
}
return db.execute(*point, 42);
```

`parameter_count()` and `read_only()` inspect syntax. Table and column resolution,
key admission, type checks, parameter errors and physical choices belong to
each execution. The same program can be used after reopen. A private edit
is visible to the transaction that invokes it. A moved program is empty
and returns `closed` on use. Preparation has no SQL effects. This C++ API
is independent of SQL-language PREPARE and EXECUTE. See the
[operation model](models/explicit-sql-preparation.md).

Positional `?` markers bind one supplied value each in SQL encounter order,
including markers in nested SELECTs. Each call checks its own parameter
values and resolves its sources and expressions against its own snapshot.
The engine can reuse immutable syntax for an exact byte match in a
one-entry cache on the calling thread. ASCII statements up to 1 KiB and
ASCII positional INSERTs up to 2 KiB qualify for retention after repeated
parsing. The larger INSERT shape omits the column list, has equal-width
VALUES rows and contains at most 512 bare sequential markers.
The 512-marker threshold governs the cache only. Internal lateral captures
come from the supplying row and have their own binding domain.

For repeated point lookups, keep the same SQL text and pass the new key
in the parameter span on each call. A syntax hit saves parsing. The cache
stores SQL text and its parsed syntax tree. The engine binds names and typed
values on each invocation. Changing threads can require
fresh parsing.
[Exact syntax reuse model](models/parser-token-text.md#repeated-sql-syntax-at-the-execution-boundary-i) · [LATERAL model](models/sql-lateral.md)

### SELECT binding and strategy inspection

`Database::explain(input, parameters)` takes SELECT text or a `PreparedStatement`.
It pins an ordinary committed generation, admits the given cells, opens
the reached metadata and binds the root. The result uses one owned row
per stage with `step`, `parent`, `operator`, `keys` and `detail`.
Preorder starts at step zero. A NULL parent identifies the root. Derived
sources include their bound blocks. Expression subqueries keep their
ordinary binding diagnostics and their internal plans stay private.

On the scalar paged path, a TABLE can report `guarded primary probe` or
`guarded pair probe`. These labels use the execution binder with the
current schema, arguments and work allowance. A NULL argument or nonzero
offset can leave `access guarded`. The description checks eligibility
without testing key presence. The `keys` field counts join equalities.

For an admitted equality and range conjunction look for
`guarded equality plus range, fallback pairs`. The `keys` count excludes
the residual comparison. The executable branch can depend on actual data
and workspace availability. A missing table can fail admission. A division
by zero reached only while visiting rows belongs to the actual query.
This native call does not execute the query, report runtime counters or
accept a mutation. See [the bound plan](models/native-select-explanation.md)
for the row contract and its limits.

## Snapshots and commits

A transaction pins the committed generation present when it begins. Its own changes
are visible to it. Other commits do not change its snapshot. A successful write
commit publishes a new generation after the persistence boundary succeeds. The
optional bounded group commit profile may publish one generation for multiple
overlapping compatible writes. An unfinished transaction
rolls back when destroyed; rollback discards private state and does not write a
compensating transaction.

Two writers can stage private edits in distinct transactions on the same
owner. Durable commit preparation and publication share a single writer
authority. Compatible overlapping writers may share a publication through
group commit. A successful statement inside an explicit transaction reports
its private effect. Check `commit()` for the durable outcome.

The default conflict unit is a table. Transactions track observed and written table names;
a writer rejects changed existence/revisions for its dependencies at commit. Writers
from the same snapshot may both commit when their table dependencies are disjoint:
their written tables are merged into the latest catalog. Reads inside either
transaction retain the original snapshot plus that transaction's own changes.
Failed database-dependent statements conservatively record observations as well.
At most 256 distinct table names may be observed per transaction; excess returns
`limit` before applying a new statement. File-backed transactions restricted to
successful unchanged-key sparse BIGINT primary equality or bounded primary-range
UPDATEs and admitted row-backed DELETEs can validate stable row identities,
record versions and enumerated
absences under the original and latest roots. Exact schema and selected row identities, versions
and values must match, with checked placement and the current cardinality
within each statement's successful work allowance. Independent inserts or
deletes can change the key index and encounter ranks. The total is bounded to
64 observed table/key pairs, including holes. A newly present observed key
conflicts. Each admitted written table requires a net edit. A SELECT,
failed observation, other mutation or unsupported predicate retains table validation. Commit persistence and
publication remain ordered under one writer authority. See
[table validation](models/concurrent-table-writers.md) and
[row-version validation](models/v3-row-version-validation.md) and
[bounded primary predicate validation](models/v3-bounded-predicate-validation.md)
and [bounded erasure rebase](models/v3-bounded-erasure-rebase.md).
Read-only transactions must not manufacture a new write generation.

`DatabaseOptions::enable_group_commit` admits at most eight overlapping
writers with successful bounded unchanged-key primary mutation histories and
at most 64 distinct observed table/key pairs in the group. A group with erasures
changes one row-backed table; replacement-only groups can span multiple tables. The leader validates actual row and snapshot
owners and publishes the union once before any member acknowledges. Incompatible
requests retain their ordinary independent outcomes in the captured order.
The optional common preparation result follows the [group model](models/v3-bounded-group-commit.md).
The published generation still identifies a logical database version, with
several disjoint acknowledged transactions potentially sharing it.
The separate `enable_automatic_group_commit` preference selects the same
bounded group authority when prospective file-backed mutations overlap.
The ordinary individual path remains available without bounded collection
for a single admitted writer. The explicit `enable_group_commit` option
retains its fixed collection policy. See [adaptive group admission](models/v3-automatic-group-admission.md).

Pure V3 placement advances the physical table revision while retaining
the logical revision. A writing transaction's observed-only tables compare
their logical revisions, allowing a purely physical consolidation without
an unrelated read-dependency conflict. Admitted exact-hit point updates
can also rebind across checked pure placement after comparing stable row
identity and values under both retained roots. General stale writes still
validate physical table revisions. See [logical and physical table revisions](models/v3-logical-table-revisions.md).

Durable owners can select the retained-small-redo profile at open. Each admitted
mode-1 publication synchronizes its WAL record and home successor before acknowledgement.
The installed prefix may remain in the sidecar until `Database::checkpoint()`,
capacity pressure or reopen. Checkpoint has no logical write generation, works
with earlier snapshots retained, and reports a retryable retirement error for a
healthy owner. Memory database checkpoint is a no-op. See
[retained redo](models/v3-retained-redo-prefix.md).

The public SQL owner selects the bounded small redo profile by default when
`enable_small_deferred_commit` is enabled. Explicit retained-redo, sealed-tail
or COW preferences take precedence over this automatic choice.
`enable_deferred_checkpoint` explicitly selects the broader deferred profile.
An admitted strictly fresh small commit synchronizes its complete redo and transfers its
home pages before acknowledging. The main anchors may lag the published SQL
epoch until explicit checkpoint or the bounded prefix is drained. Checkpoint
settles the latest home boundary and then retires the WAL; reopen replays the
entire checked chain. A failed retirement leaves the checkpoint debt pending
on a healthy owner. Retry settlement before arming another record. Earlier
retained readers continue resolving their qualified main pages.
[Deferred home checkpoint](models/v3-deferred-home-checkpoint.md).

For maintenance between bursts, `checkpoint_if_needed(minimum_records)`
checks the number of pending physical records under writer ownership.
A positive threshold returns false below it, including on memory owners.
A hit excludes readers through mandatory settlement and returns true.
An installed standalone obligation counts as one. A failed settlement
preserves the retry count, even after truncation. Zero raises an argument
error. The [conditional checkpoint](models/v3-conditional-checkpoint.md)
skips scheduled sparse release. Use `checkpoint()` for an unconditional
barrier including any empty sidecar obligation and scheduled maintenance.
A call can wait for a writer even below threshold. Schedule it away from
request handling when that wait matters.

For best-effort maintenance call `try_checkpoint_if_needed(minimum_records)`.
Both lock acquisitions use one immediate attempt. `busy` permits a later
attempt and gives no information about the record count. A successful
decline below threshold returns `false`. A successful settlement returns
`true`. Storage work after admission is synchronous and can block. Handle
a reached I/O or indeterminate outcome exactly as for ordinary checkpoint.

When a different transport completes its required main synchronization, the
explicit broader profile may acknowledge before retiring the already installed WAL record.
Compatible installed mode-1 records may share a bounded prefix. A single
fallback record retains a mandatory retirement obligation before the next arm.
Explicit checkpoint settles that record without another main barrier.
[Installed redo retirement](models/v3-installed-redo-retirement.md).

The optional large fresh-tail intent profile permits only a complete,
disjoint fresh physical extension. It synchronizes the prepared intent,
data, separate commit seal and target anchor in that order. Immediate
retirement also synchronizes the cleared WAL before acknowledgement.
Acknowledgement is still after the complete durable home boundary.
Unsealed interrupted tails can roll back under the checked original
base; the complete seal binds the checked roll-forward target.
See [sealed tail intent](models/v3-tail-intent.md).

The public SQL owner admits wholly fresh extensions with at least 4,096 logical
frames through the automatic large COW profile, controlled by
`enable_large_cow_commit`. The `enable_cow_commit` option admits the broader
eligible COW domain; an explicitly selected sealed mode excludes the automatic
choice. The full logical frame quota and the same independent placement and
credit guards apply. Metadata COW synchronizes the provisional WAL marker
first. The fresh pages and target anchor share the next main synchronization.
Both intent profiles can defer installed-record retirement under the explicit
broader checkpoint policy. A complete COW
prepared marker identifies the sole provisional transition during recovery.
See [COW intent](models/v3-cow-intent.md) and
[consuming staged publication](models/v3-consuming-staged-publication.md).
Explicit consolidation depends on the `COLUMN` and `HYBRID` tables with a
nonempty delta in its captured snapshot. It publishes their new layouts
together. Other tables retain their revisions, so disjoint writers can commit.
For durable tables with an admitted row-backed placement, consolidation
retains the prior data graph and advances the logical consolidated prefix.
If allocation fails during consolidation preparation, it returns `limit` and
discards its private placement candidate before entering commit.
Successful commit, conflict rollback and explicit rollback release snapshot and
database ownership. Keeping an inactive transaction handle alive therefore does
not by itself retain an old generation or the file lock. Result rows remain owning
values independent of transaction lifetime.

Snapshot acquisition does not take the commit mutex. A transaction beginning while
another writer performs persistence I/O may pin the earlier committed generation.
The new generation becomes visible only after persistence succeeds and publication
occurs. At most 128 acquisitions can hold hazard slots simultaneously, with at most
16 pointer-validation attempts per acquisition; exhaustion returns `busy`. These
limits do not cap the number of already pinned transactions.

For a durable handle, each acquired publication pins a file root.
The file admits up to 4096 distinct live generations, including the
current root and a prepared successor. A commit requiring another slot
returns `busy` before arming durable publication. Readers of a retained
root can share file access through bounded independent SELECT cache lanes;
metadata mutation, reclamation and publication retain exclusive file ownership.
A prepared durable writer can transfer its admitted pages while SELECTs
continue on protected immutable roots. A reader still sees its selected
committed generation throughout a statement or explicit transaction.
[Concurrent V3 SELECT](models/v3-concurrent-select.md) specifies admission
and cache lifetime. [Durable read overlap](models/v3-durable-read-overlap.md)
specifies the protected transport window.

For a file owner, `DatabaseOptions::max_waiting_readers` bounds the FIFO
shared by durable SELECTs and private mutations or consolidation that
borrow a SELECT lane. The default is 64 waiters per owner. Zero permits
immediate grants only. Values above 65536 fail open with `invalid_argument`.
When all lanes are occupied and the FIFO is full, admission returns `busy`
before any private edit. The oldest queued caller receives the next available
lane. An autocommit SELECT acquires its snapshot after receiving the lane
and shared file access. It can therefore see a publication that completed
while it waited. An explicit transaction keeps its original snapshot across
admission. It can pin a root independently of this limit.

An admitted file-backed SELECT can let a writer publish between blocks of
ordinary scalar input or while staging complete relational source rows
without a transaction overlay. It retains its lane and exact SQL generation.
When it resumes, it checks owner health before further cursor access. A
commit with an unknown outcome during this interval can therefore return
`indeterminate` to the SELECT. After [scalar detachment](../adr/0111-v3-terminal-scalar-read.md),
ordering and result preparation can complete on already acquired data even
if the owner later becomes unhealthy. The queue limit bounds callers, with
no guarantee about wall-clock delay or writer priority.

Indeterminate commit outcomes poison atomic database health. New snapshot acquisition
checks that state before and after pinning, and an operation observing poison fails
with the indeterminate outcome contract. Already running operations are not forcibly
cancelled. Open rejects targets without lock-free native publication/health metadata;
shared ownership, allocation and complete query operations have no lock-free promise.

### Withdrawal during SELECT admission

`Database::query_with_admission(sql, admission, values)` accepts text or
a prepared SELECT. Use `ReadAdmission{.deadline = cutoff, .stop = token}`
with a monotonic `std::chrono::steady_clock` cutoff and a `std::stop_token`.
Each guard can be omitted. An inactive token and the maximum time point
allow ordinary waiting.

A stop request yields `cancelled` and expiry yields `timed_out`.
Stop wins a simultaneous observation. Withdrawing returns any assigned lane.
Other waiting callers keep FIFO order. Full capacity still returns `busy`.
An already observed poisoned owner follows normal reconciliation rules.

By default the last check precedes evaluation. To withdraw a running
autocommit SELECT use `ReadAdmission{.stop = token, .check_execution = true}`.
With either guard active, an admitted durable call also checks while
waiting for its first shared file access. It returns its lane without
pinning a snapshot on withdrawal. After a successful grant it selects
the current publication as usual. This option also checks both guards
before successful delivery and every 8,192 completed cooperation steps
on file-backed scans. A cancellation discards the entire
answer. A statement error reached first retains its original diagnostic.
A short lookup, in-memory query, private sort or I/O can finish all its work
before the next check. Lock reacquisition can extend beyond the deadline.
Writes and transaction completion keep their usual rules. See the
[withdrawal model](models/bounded-read-withdrawal.md).

### Explicit V3 physical release [I]

`Database::release_unreachable_space()` is an explicit serialized file operation.
It returns `Result<std::size_t>` with the number of submitted 16-KiB absent page
addresses, including already sparse coordinates. This measure is independent of
allocated block counts. A memory owner returns `unsupported`. An older retained
reader or active raw pin returns `busy`. A healthy empty owner can return zero.
Physical maintenance checks the owner, settles pending checkpoints and checks
both durable graphs before submitting any sparse ranges. A checkpoint failure
retains its existing error and owner-health outcome. Unsupported native sparse
operations report `unsupported` and the engine uses no zero-write fallback.
An I/O error after a range submission may leave some absent bytes physically
sparse. The committed generation, SQL contents, main extent and reuse authority
remain intact. A healthy retry requires the complete proof again. Maintenance
never publishes a SQL generation or grants allocation credits. Later
`Database::reclaim_pages()` can independently certify those pages for reuse.
See [physical release](models/v3-unreachable-space-release.md).

### Optional generation-paced maintenance [I]

A nonzero `DatabaseOptions::checkpoint_release_interval` requests sparse
maintenance under the same exclusive writer gate on explicit checkpoints.
Zero is the default. The first interval starts at generation zero on every
open. After a successful automatic or manual release, even an empty one,
the next attempt needs at least that many later generations. The scheduler
runs after mandatory redo retirement. Earlier snapshots and outstanding pins
defer the attempt to another checkpoint. Other checked failures propagate.
A reported physical error can therefore follow successful redo retirement.
Retried operations inspect both durable anchors from scratch. Memory
checkpoints remain empty. Commit-side barriers do not run the optional pass.

### Physical commit observations [I]

Set `DatabaseOptions::collect_commit_metrics` at open and call
`Database::last_commit_metrics()` to inspect the latest acknowledged physical
generation on that owner. The call waits for the writer. Concurrent callers may
observe a later commit and a group shares one publication. A disabled or memory
owner and a freshly opened file yield an empty optional. Rollback and explicit
checkpoint leave the last observation intact.

`Transaction::commit_with_metrics()` commits under the same rules as
`commit()` and returns the physical sample captured by its own publisher.
A combined group reports the same transfers to each participant. Count a
generation only once per owner when summing physical bytes. Individual
fallback reports each participant's own generation. Successful calls without
a measured file mutation return an empty optional, even after earlier writes.
Failures return the ordinary commit error. The receipt is transient and
cannot resolve an indeterminate outcome after reopening.

The [`CommitSchedule`](models/v3-bounded-group-commit.md) in `receipt.schedule`
describes the writer that published this generation. `participants` counts
SQL requests in that publication. Storage-only generations have zeroes in
every schedule field.
`captured` counts requests collected together, including those later
handled individually. It is zero for a bypass and one for a captured
singleton. `queue_ns` runs from the first enqueue to capture, including
collection and any wait behind a previous batch. It excludes entry into
the queue mutex and delivery to callers. When the group plan declines,
`declined_group_ns` includes its speculative waits. Each successful
individual publication repeats these shared intervals and reports one
participant. Count these intervals once per nonzero `capture_id` within
that open owner. The identifier increases at capture and survives individual
fallback across generations. Zero signals bypass or counter exhaustion.
For zero, omit cross-generation capture totals and still count physical
transfers once per owner and generation. Keep application request IDs to
identify rejected peers. Equal durations cannot establish shared ownership.

`writer_wait_ns` measures acquisition of the writer mutex on the successful
path. `preparation_ns` runs from that acquisition to catalog publication
entry and includes `initial_gate_wait_ns` for pre-transfer exclusive access.
It can include private append evaluation under writer ownership. Earlier
speculative routes and preceding individual fallback commits have their
own costs. Measure request latency separately through acknowledgement.

`publication_ns` starts after physical preflight and spans predecessor
settlement through adoption. It includes `retirement_ns` for mandatory
retirement of earlier acknowledged work, synchronization waits and
`read_gate_wait_ns` for exclusive reacquisition after transport. Avoid
adding these nested intervals to their enclosing totals. `read_overlap`
records a gate opening, which can occur even when no reader enters.
Main and WAL counters include successful native writes and synchronization,
including any initial empty WAL binding barrier. A deferred obligation
for this generation and retained prefix counts describe different state.
Measure explicit checkpoints independently. See the
[measurement model](models/v3-automatic-small-deferred-commit.md).

## Parallel engine options

`Database::open(path, DatabaseOptions)` accepts `max_workers`, counting the caller.
The default zero selects at most eight participants from the reported hardware
concurrency, with a minimum of one; one is serial, and explicit bounds two through
sixteen are accepted. The same bound determines how many independent durable
SELECT cache lanes the owning database admits. A greater value returns
`invalid_argument`.

Physical column consolidation builds independent columns. The following modes are
enabled by `Database::open(path)` and by default-initialized options. They use
one lazy per-database executor.

- `enable_parallel_select_scans` builds eligible fixed-width projections,
  evaluates bound BIGINT comparisons and NULL tests, and counts present values
  for direct `COUNT(column)` expressions, including in large groups. It can
  reduce direct fixed-width extrema and use checked summaries for BIGINT
  sums, and prepare cardinalities for eligible packed keyed joins. The caller
  retains SQL work charging, pagination and expression error ordering.
- `enable_parallel_consolidation_ranges` splits tall columns into disjoint row
  ranges when there are spare worker slots, including on one-column tables.
- `enable_parallel_writes` prepares eligible bulk predicate results or
  composite key orders in private ranges. The transaction settles results
  before applying its row edits.

Two additional scheduling experiments use the same executor and require an
explicit flag.

- `enable_parallel_queries` copies ranges of consolidated SELECT input into
  owned rows. The caller evaluates predicates, aggregates, ordering and paging
  on the same row sequence used by serial execution.
- `enable_catalog_wide_consolidation` runs eligible `(table, column)` tasks in
  one explicit consolidation batch, including tasks from one-column tables.
  One commit publishes the finished candidate catalog.

`enable_paged_consolidation` separately opts into bounded private staging for
eligible durable fixed-coordinate columns, including nullable BIGINT and
admitted mixed schemas. Explicit consolidation with this option also considers
live row-record replacements within a complete logical column prefix. A
compound key elsewhere in the catalog can require ordinary transaction
staging for that request. A volatile witness on the current publication
can avoid rediscovering already placed tables. Reopen requires fresh
discovery. See the [paged consolidation contract](models/v3-paged-consolidation.md)
and [physical placement rules](models/v3-incremental-column-groups.md).

`parallel_thresholds` accepts positive minimum workload sizes at open. Zero
returns `invalid_argument`.

| Field | Default | Unit |
| --- | ---: | --- |
| `select_materialization_min_rows` | 256 | Rows in the consolidated base |
| `select_materialization_min_cells` | 4,096 | Cells in the consolidated base |
| `select_scan_min_rows` | 32,768 | Rows requiring a scan, including members of one group |
| `consolidation_min_rows` | 256 | Rows for per-table consolidation, or rows per job when splitting a column |
| `catalog_consolidation_min_cells` | 512 | Cells across eligible tables |
| `consolidation_range_min_rows` | 32,768 | Total rows in a table eligible to split its columns |
| `select_projection_min_cells` | 65,536 | Fixed-width SELECT result cells in the selected window |
| `write_preparation_min_rows` | 16,384 | Rows in an eligible bulk predicate scan |
| `append_preparation_min_key_cells` | 4,096 | Incoming key cells in an eligible composite append |

Set an individual flag to `false` to disable its schedule, or set
`max_workers = 1` to use serial execution. A busy pool admits no callbacks
for the rejected batch, and that operation continues on its caller thread.
Commit and storage I/O use the existing writer authority. See
[concurrency v1](concurrency-v1.md#bounded-parallel-engine-batches) for the
admission, ownership and failure contracts.

```cpp
const glifistore::DatabaseOptions options{
    .max_workers = 4,
};
auto database = glifistore::Database::open("example.gsdb", options);
```

## SQL subset

The frontend accepts one CREATE TABLE, INSERT VALUES, INSERT SELECT, SELECT, UPDATE or DELETE
statement per parse. Positional `?` parameters carry typed values. Binding checks
parameter count and type. Unquoted identifiers are case-folded and string
literals preserve their contents.

### Naming a source and combining two answers

```sql
WITH active(id, label) AS (SELECT id, label FROM events WHERE id >= ?)
SELECT id, label FROM active WHERE id < ?
```

A SELECT root or an INSERT query source may define multiple nonrecursive
common table expressions. Each definition binds exactly once as a named
operand in the FROM tree of a later definition or the outer query, including
either operand of UNION ALL. An alias at the use site hides the definition
name. Supply a column list either in the declaration or after an explicit
correlation name at the use site, as in `FROM active AS a(id, label)`. Physical source
names are tracked through the resulting ordinary derived operands. Markers
retain SQL text order even when the query visits definitions in reverse.
The existing 16 nested-block and four-level depth checks cover the expanded
tree. Recursive, unused, nested and repeated references are unsupported.

```sql
SELECT id AS item, label FROM events WHERE id < ?
UNION ALL
SELECT id, description FROM archive WHERE id >= ?
```

Two ordinary SELECT blocks can feed one root `UNION ALL`. Both bind on the
same snapshot before row evaluation. Match projection width and inferred
types by position. Untyped NULL is compatible with either side. The first
block provides output labels. The engine appends the first answer followed
by the second and retains duplicates, with no global sort. The statement
shares one work budget and one result allowance across both inputs.
A failure in the second block discards the entire answer. EXPLAIN shows
a `UNION ALL` parent and both SELECT children in encounter order.

This subset admits exactly two root blocks. Each can use DISTINCT inside
its own SELECT. Set-level DISTINCT, ORDER BY, OFFSET, FETCH, chained or
nested set operations remain open. See
[common table scope](models/single-use-common-table.md) and
[shared output accounting](models/union-all-evaluation.md).

### Appending a query result

```sql
INSERT INTO archive (id, description)
SELECT id, label FROM events WHERE id < ? ORDER BY id
```

The source can use the supported SELECT forms, including joins, aggregates
and derived tables. It runs once against the transaction view before any
target row is staged. This includes earlier private changes. A self-copy
reads its original input exactly once. Placeholders belong to the SELECT.
A source error is reached before target checks. Each projected position
maps to the corresponding target position. VALUES coercion, omitted-column
and key checks apply to reached rows. An empty answer still checks table,
column names and degree and stages no edit. An error discards the whole
append. Successful execution returns the count in `affected_rows`.
The paged API returns the same count and no data pages.

The engine retains the bounded ordinary SELECT result while staging the
append. The source and destination have separate statement work limits.
A writing transaction validates all observed source and target tables at
commit, including skipped subqueries. See the [transaction model](models/insert-select-snapshot.md).

### Query expressions

SELECT supports WHERE, GROUP BY and HAVING with COUNT, SUM, MIN
and MAX. HAVING evaluates a nullable Boolean over each group and emits only
groups for which it is TRUE. Without GROUP BY it tests one global group, also
when WHERE leaves no rows. Bare column references outside aggregates must use
grouping columns. MIN and MAX ignore NULL, preserve the first representation
of an equal extremum and return NULL on empty or all-NULL input.

Scalar comparisons include `[NOT] BETWEEN` with optional `ASYMMETRIC` or
`SYMMETRIC`, `IS [NOT] DISTINCT FROM` and Boolean tests
`IS [NOT] TRUE|FALSE|UNKNOWN`. BETWEEN includes its endpoints and follows
SQL's three-valued logic. The distinct predicate and Boolean tests always
return TRUE or FALSE, including on NULL. Use parentheses around a comparison
result to compare it again. A Boolean truth test can follow a comparison directly.
When using a logical NOT expression as a scalar operand, enclose it in
parentheses. See the [scalar comparison model](models/sql-comparison-predicates.md),
[HAVING model](models/sql-having.md) and [MIN/MAX model](models/sql-min-max.md).

Scalar expressions also admit searched `CASE WHEN predicate THEN value` and
simple equality `CASE operand WHEN key THEN value` with optional ELSE and
required END. The engine binds every arm, checks one common non-NULL result
type and evaluates only the selected result. A missing ELSE produces NULL.

`IN` and `NOT IN` admit nonempty parenthesized scalar lists. Each evaluated
operand is checked in source order. A match determines the Boolean result.
When no value matches, a comparison with NULL yields UNKNOWN for either form.
`LIKE` and `NOT LIKE` accept UTF-8 TEXT, with case-sensitive character matching.
Percent matches any sequence, underscore matches one Unicode scalar, and
ESCAPE recognizes one character used before percent, underscore or itself.
See the [CASE model](models/sql-case.md), [IN model](models/sql-in-list.md)
and [LIKE model](models/sql-like.md).

Use `(x, y)` or `ROW(x, y)` as operands of row predicates. Tuple comparisons,
BETWEEN, IN value lists and DISTINCT FROM require operands of the same degree
with comparable fields. Ordering is lexicographic. A mixed NULL and non-NULL
tuple satisfies neither IS NULL nor IS NOT NULL. Tuple fields stay scalar and
the result of a predicate is a scalar Boolean. [Row predicate model](models/sql-row-predicates.md)

`(start, end) OVERLAPS (start, end)` compares periods on a common datetime
axis. A pair may specify an admitted interval as its second field. Reversed
endpoints are ordered chronologically, equal endpoints represent an instant,
and two nonempty periods that only touch at an endpoint are disjoint. Missing
endpoints follow three-valued logic. [OVERLAPS model](models/sql-overlaps.md)

`SIMILAR TO` and `NOT SIMILAR TO` match the whole UTF-8 subject. They accept
Unicode literals, percent and underscore, alternation, grouping, repetition
with `*`, `+` or `?`, bounded bracket sets and one Unicode ESCAPE character.
Brace quantifiers and named character sets produce an unsupported diagnostic.
The pattern and automaton caps are specified in the [SIMILAR TO model](models/sql-similar.md).

SELECT accepts a table alias with optional AS. The alias supplies the qualifier
for source columns and `alias.*`. Without an alias the table name qualifies
columns. Qualified references can appear in projections, WHERE, GROUP BY,
HAVING and ORDER BY. The catalog still resolves the original FROM name.
See [SELECT relation scope](models/sql-select-relation-scope.md).

SELECT ALL is the default. SELECT DISTINCT compares the complete projected
row, treats NULLs as equivalent for duplicate elimination and keeps the first
representative. OFFSET and FETCH count distinct rows in a DISTINCT query.
When an unquoted column named `all` or `distinct` appears directly after SELECT
and before `+` or `-`, quote the name to select the column interpretation.
See the [SELECT quantifier model](models/sql-select-quantifier.md).

SELECT can sort by one or more projected column names or explicit aliases using
`ORDER BY name [ASC|DESC] [NULLS FIRST|LAST]`. Commas separate keys. Earlier keys
take priority, and a key must identify exactly one selected column or alias.
A qualified sort key identifies a directly projected source column, including
one with a projection alias.
Ascending direction and NULLS LAST are the defaults. TEXT uses bytewise ordering
and BOOLEAN sorts false before true in ascending order. Rows equivalent on every
key have unspecified relative positions. Include a distinguishing key for a
deterministic order within a snapshot.

SELECT accepts `OFFSET count ROW|ROWS` and `FETCH FIRST|NEXT [count] ROW|ROWS ONLY`
after WHERE, GROUP BY, HAVING and ORDER BY. Either clause may stand alone. When both
appear, OFFSET comes first. A count is an unsigned decimal token in BIGINT range or a
positional `?` bound to a nonnegative BIGINT. Omitted FETCH count means one.
Explicit zero FETCH returns empty rows with the selected columns. Wrong parameter
types, negative counts supplied as parameters and incorrect parameter arity
return `invalid_argument`. FETCH PERCENT and FETCH WITH TIES return
`unsupported`.

SQL windowing counts filtered result rows or completed groups. For example,
`SELECT client, COUNT(*) AS n FROM invoices GROUP BY client ORDER BY n DESC, client FETCH FIRST ROW ONLY`
returns one aggregate result while counting every row in its group. An ordered
query with positive FETCH accounts for candidate projections and their
required evaluations before slicing. Checked ordered strategies may defer
physical projection of discarded rows when their evaluations, work and
failure order are preserved. An unordered SELECT ALL skips projections before
its OFFSET. An unordered SELECT DISTINCT projects those rows to resolve
identities and can stop once its distinct FETCH is complete. The separate
[execution limits](#scope-limits) apply before any output is delivered. See the
[ordering model](models/select-ordering.md) and
[paging model](models/frontend-tooling.md#select-result-window-contract-i).

Scalar types include BIGINT/INTEGER, DOUBLE PRECISION/DOUBLE/REAL, TEXT/VARCHAR,
BOOLEAN, DATE, TIME, TIMESTAMP, INTERVAL and DECIMAL/DEC/NUMERIC. The native API
accepts and returns owning typed values. NULL uses the existing three-valued expression
rules. A table can declare one primary key inline for a single column or with
`PRIMARY KEY (column, ...)` as a table constraint. All components become
non-nullable. A repeated component value is admitted when its complete key
tuple is distinct. Explicit `NULL` conflicts with `PRIMARY KEY` in either
declaration order. The constraint uses the admitted types and declared key
order in memory and after reopening a durable table. See the
[operational model](models/composite-primary-key.md).

- DATE uses the proleptic Gregorian calendar in years 0001–9999. A typed
  literal uses `DATE '2000-02-29'`.
- TIME and TIMESTAMP use microseconds. The bare declarations and their
  WITHOUT TIME ZONE forms store civil values. Examples are `TIME '12:34:56'`
  and `TIMESTAMP '2000-02-29 12:34:56.123456'`. A declaration such as
  `TIMESTAMP(3)` sets the fractional seconds precision. The range is zero
  through six. Assignment requires exact representation at that precision.
- The WITH TIME ZONE declarations accept literals with numeric offsets
  through ±14:00, such as `TIME '01:00:00+01:00'`. They normalize to UTC
  and compare by normalized value. TIME wraps at midnight. TIMESTAMP checks
  years 0001–9999 after normalization. Output displays the normalized value
  with `+00:00`. `ts AT TIME ZONE 'Europe/Rome'` converts a civil TIMESTAMP
  to a zoned instant or an instant to a civil TIMESTAMP in the named zone.
  Binding uses the native macOS rule inventory. A nonexistent or ambiguous
  civil time returns an error. Reopened values retain their stored coordinates
  across platform rule updates.
- `INTERVAL YEAR TO MONTH` stores signed months. `INTERVAL DAY TO SECOND`
  stores signed microseconds. Literals can use individual or consecutive
  fields in either family, such as `INTERVAL '14' MONTH` and
  `INTERVAL '-1 02:03:04.5' DAY TO SECOND`. Column declarations admit the
  same qualifiers. `INTERVAL DAY(3) TO SECOND(2)` admits up to three
  leading digits and two fractional digits. An interval assignment must
  fit its declared leading field and resolve exactly at its last field.
- DECIMAL defaults to precision 18 and scale 0. Declarations accept
  precision 1–18 and scale 0–precision. `CAST('12.30' AS DECIMAL(8,2))`
  constructs an exact value. Casts accept decimal text, BIGINT, DECIMAL and
  NULL. DECIMAL columns accept DECIMAL and BIGINT and retain the declared
  scale. Exact conversions reject overflow and discarded nonzero digits.

These scalars support typed comparison, predicates, grouping, ordering, COUNT
and primary keys. DECIMAL supports unary sign, addition, subtraction, SUM,
multiplication, division and `ROUND(value[, scale])`. Addition, subtraction and
SUM align to the greatest operand scale. SUM follows encounter order.
Multiplication starts with the sum of operand scales, with eighteen fractional
places at most. It can remove redundant fractional zeros to fit the coefficient.
Division uses the greatest of six and the two operand scales.
ROUND uses scale zero by default and accepts BIGINT scales from 0 to 18.
When one of these three operations drops fractional digits, it rounds to
nearest with ties away from zero. The coefficient limit is eighteen digits.
Unadorned decimal-point and exponent literals retain DOUBLE semantics.

Intervals support same-family addition, subtraction and SUM, and exact
multiplication and division by BIGINT. A calendar month shift clamps to the
last day of the resulting month when needed. A day-time shift on DATE
produces a civil TIMESTAMP and a shift on a clock time wraps at midnight.
Subtracting two datetimes of the same type produces a day-time interval.
Zoned calendar arithmetic applies to the normalized UTC coordinate.
[Temporal operations model](models/temporal-operations.md)
[Decimal operations model](models/sql-scalar-completion.md)

### Relational queries and search

| SQL form | Observable behavior |
| --- | --- |
| `[INNER] JOIN`, `LEFT/RIGHT/FULL [OUTER] JOIN`, `CROSS JOIN` and comma-separated sources | Qualified joins accept `ON` or `USING`. Each TRUE match contributes one row per pair, including duplicates. FALSE and UNKNOWN are nonmatches. Preserved unmatched rows receive NULLs for the absent side. Explicit joins bind before commas. Parentheses group joined operands. [Join model](models/relational-joins.md) |
| `JOIN … USING (column, …) [AS alias]` and `NATURAL [INNER\|LEFT\|RIGHT\|FULL] JOIN` | Compare named keys with ordinary typed equality. NATURAL uses common visible column names in left operand order and matches every pair if there are no common names. A bare `*` exposes merged keys once, followed by the remaining left and right columns. A merged key comes from the present side for an unmatched outer row. Qualified references and stars still expose the original operand keys. The optional USING alias qualifies only the merged keys. [Join model](models/relational-joins.md#visible-columns-and-matching) |
| Named tables and `(SELECT …) [AS] alias` as FROM operands | A derived SELECT binds independently against the same snapshot and parameter sequence. A table correlation name hides the base name. A named or derived table alias may supply a parenthesized column list with one distinct name per column. |
| `LATERAL (SELECT …) [AS] alias` | The SELECT can use columns supplied by earlier comma operands and by the left side of an enclosing join. Local names take precedence. Each supplying row runs the dependent SELECT with its own captured values. A LEFT join emits a NULL-extended row when no candidate satisfies the join condition. A RIGHT or FULL join rejects a lateral dependency on that join's left operand. [LATERAL model](models/sql-lateral.md) |
| Scalar `(SELECT …)`, `EXISTS`, `IN` and `NOT IN` subqueries | Each inner SELECT resolves its own FROM names on the same snapshot. A scalar subquery requires one result column and returns NULL on zero rows. Multiple rows cause a cardinality error. An empty IN result yields FALSE even for a NULL probe. A nonempty result with a NULL and no match yields UNKNOWN. A statement admits 16 nested SELECTs and four nested levels, including derived tables. [Subquery model](models/sql-subqueries.md) |
| `ROW_NUMBER()`, `RANK()`, `DENSE_RANK()` | An inline OVER clause accepts PARTITION BY and ORDER BY on source columns. Rank functions require ordering, preserve peer ties and restart at one per partition. ROW_NUMBER accepts an empty specification. Window ordering determines the calculation. An outer ORDER BY specifies delivery order. [Ranking model](models/sql-ranking-windows.md) |
| `op ANY/SOME/ALL (ARRAY[…])` | Compare a scalar or a ROW with enumerated values of matching degree. The empty array gives FALSE for ANY/SOME and TRUE for ALL. Elements and comparison results follow the ordinary typed NULL rules. [Structured predicates](models/structured-predicates.md) |
| `IS [NOT] JSON` and `JSON_EXISTS(document, path)` | Validate a TEXT document, optionally testing VALUE, OBJECT, ARRAY or SCALAR. Follow a literal strict path through named members and zero-based subscripts. SQL NULL produces UNKNOWN. A path reaching JSON null exists. [Structured predicates](models/structured-predicates.md) |
| `FULLTEXT_MATCH(document, query)` | Test whether every distinct search term occurs as a whole term in the document. Terms may appear in any order. For non-NULL inputs the scan validates UTF-8, folds ASCII case and preserves accents. An empty set of search terms yields FALSE. [Text search model](models/sql-fulltext-match.md) |

For an independent `INNER JOIN` such as `ON a.id=b.id AND a.x<b.x`, the
engine can use equality keys to skip impossible comparisons. The bounded
preview requires nonnullable BIGINT inputs, one to seven direct equality
comparisons and one direct range comparison between the operands. It
reserves the ordinary SQL work for every candidate, including unequal
keys, and checks intermediate limits against all equality hits before
filtering. Many duplicate keys can therefore force the ordinary nested
loop even when few rows survive. An arithmetic expression can still fail
on the first unequal pair because `AND` evaluates both sides.
To try a proof for heavily repeated keys, set
`DatabaseOptions::enable_join_window_pruning` to true when opening the owner.
If an equality preview exceeds its pair budget, the optional check can
eliminate entire equality runs that cannot pass the signed range condition.
It requires resident operands. A run with even one possible survivor retains
its full charge against the estimate. Ordinary SQL work, intermediate
limits and first errors still apply. The default remains off pending
comparative native qualification.
[Admission and work accounting](models/execution-algebra.md)

```sql
SELECT c.id, o.order_id,
       ROW_NUMBER() OVER (PARTITION BY c.id ORDER BY o.order_id) AS position
FROM clients AS c
LEFT JOIN (SELECT client_id, id FROM orders) AS o (id, order_id) USING (id)
WHERE c.id IN (SELECT client_id FROM subscribers)
ORDER BY c.id, order_id;
```

A LEFT join can select the greatest order ID for each client and retain a row
for clients with no orders.

```sql
SELECT c.id, o.order_id
FROM clients AS c
LEFT JOIN LATERAL (
    SELECT id AS order_id FROM orders
    WHERE client_id = c.id
    ORDER BY order_id DESC FETCH FIRST ROW ONLY
) AS o ON TRUE
ORDER BY c.id;
```

Within a lateral SELECT, direct `GROUP BY` and qualified `ORDER BY` keys and
the column keys of ranking windows refer to local sources. A projected
correlation can be sorted by its output name or alias. Expression subqueries
bind independently, including inside the lateral SELECT.

Every syntactically referenced source table counts toward a writing
transaction's existing read dependencies, including a table inside a skipped
branch. See [ADR 0041](../adr/0041-relational-read-dependencies.md).
The executable subset leaves partitioned joins, correlated expression
subqueries, named windows, explicit window frames, broader set operations,
recursive common tables, foreign keys, stored ARRAY/JSON/ROW columns
and full-text indexes open.

ROW, COLUMN and HYBRID record physical intent. Explicit `consolidate()`
can build column layouts for eligible COLUMN and HYBRID deltas or retain the
exact checked row-backed layout while advancing its logical prefix. AUTO returns
`unsupported`. A single statement is atomic. Rejection on a later row
discards the entire statement's changes and preserves earlier successful
statements in the transaction.

## V3 SELECT execution

File-backed reads bind to a retained V3 root or the transaction's owning
table overrides. A scalar source reads checked row, index and column pages as
needed. Nested and joined sources use checked private owners for admitted
intermediates. The engine can keep small inputs and key metadata resident and
page larger row payloads, sort records, grouping and join intermediates on
their qualified paths. Memory, scratch I/O and SQL work remain separate costs.
[Scalar cursor](models/v3-paged-select-execution.md) · [Relational executor](models/v3-paged-joins.md) · [Paged results](models/v3-paged-statement-results.md)

Eligible unary BIGINT and TEXT primary-key equality can seek the checked
index and verify the reached row. An index miss requires directory
confirmation. An admitted native TEXT miss can reuse a previously checked
open absence interval for the exact owning epoch. Some bounded BIGINT
ranges and inline TEXT scans avoid materializing excluded rows after
validation. An unfiltered eligible `COUNT(*)` can count checked live
locators without reading record payloads. Required row checks occur when
a statement requests those payloads.
[Checked table reader](models/v3-paged-table-read.md) · [Scalar ordering and aggregation](models/v3-paged-ordered-and-aggregate-select.md)

Native scalar SELECTs can reuse checked table metadata, completed counts
and small ordered windows when each entry's exact file, epoch, table and
query guards hold. Each call still performs its required SQL bindings and
resource accounting. A different owner or generation requires its own
checks. A first probe or scan, a repeated call and a cold database reopen
have different physical costs.

## Scope limits

| Boundary | Current admission limits |
| --- | --- |
| SQL input | 1 MiB of SQL text, 65,536 tokens, 8,192 expression nodes per statement and 128 levels per expression tree. |
| Query shape | 64 sources per SELECT block, 16 joined-table parenthesis levels, 16 nested SELECTs in one statement and four nested SELECT levels. |
| Stored catalog | 128 tables, 1,000,000 live rows per table, 30,000,000 cells and 320 MiB of accounted catalog bytes. Table width is at most 10,000 columns. |
| Scalar and parameter text | 1 MiB per TEXT value or parameter. |
| Projection and ordering | 10,000 expanded projection columns and 10,000 ORDER BY keys. |
| Results, ordered candidates and materialized join stages | 100,000 rows, 1,000,000 cells and 64 MiB of accounted payload at the applicable boundary. Specialized paths preserve the admitted logical bounds. |
| SQL work | 10,000,000 units per statement. Reached grouping, DISTINCT and ordering key comparisons draw from this budget. TEXT comparisons also account for potential shared prefixes. |
| V3 persistence | Separate main-file and WAL extent checks. The public file owner admits up to 1 GiB of WAL bytes. Large overflow workloads can reach it before the logical catalog limit. |

These are independent limits. A narrow query can scan a million admitted
rows and return a small result. Fetching pages of a result still uses the
result limits above. A larger table can exceed the work budget for a query
whose per-row cost is higher. Without ORDER BY the result order is
unspecified. Equal ORDER BY keys have unspecified relative positions.
Compare current limits, measured workloads and open targets in the
[capacity specification](capacity-performance-targets.md) and
[native reference comparison](../development/reference-comparison.md).
