# First session with SQL and C++ {#usage_guide}

Create a table in the terminal, commit two readings and reopen the database
to check the stored values. To embed the same engine directly, skip to
@ref usage_cpp "the C++ example". The example uses an independent
`:memory:` database that lasts only as long as its owners.

@ref usage_sql "SQL session" · @ref usage_cpp "C++" · @ref usage_batches "Result batches" ·
@ref usage_maintenance "File maintenance" · @ref usage_errors "Errors"

@tableofcontents

## Run a file-backed SQL session {#usage_sql}

Build the CLI from the repository root with a native macOS C++23 toolchain,
CMake 3.25 or later and the formatter version pinned in `.clang-format-version`.
The [build guide](https://github.com/gipidevdor/GlifiStore/blob/main/docs/development/building.md)
shows the prerequisites and installation commands.

```sh
cmake --preset release
cmake --build --preset release --target glifistore
```

Create a fresh file in a scratch directory. The CLI accepts one complete SQL
statement per line, up to 1 MiB. Dot commands occupy whole lines of their own.

```sh
scratch=$(mktemp -d) || exit 1
build/glifistore "$scratch/readings.gsdb" <<'SQL'
CREATE TABLE readings (id BIGINT PRIMARY KEY, amount BIGINT) STORAGE HYBRID;
.begin
INSERT INTO readings VALUES (1, 42), (2, 58);
SELECT COUNT(*), SUM(amount) FROM readings;
.commit
.quit
SQL
```

The SELECT prints `2` and `100` separated by a tab. It sees the two private
inserts because it runs in their transaction. The schema was created in
autocommit mode. The inserts become visible to new transactions after
`.commit` succeeds.

After the first process exits, open the same path and read the committed data.

```sh
printf '%s\n' 'SELECT id, amount FROM readings ORDER BY id;' |
  build/glifistore "$scratch/readings.gsdb"
```

The two output records contain `1` and `42`, then `2` and `58`, with a tab
between the fields of each record. `ORDER BY id` makes the order explicit.
The main file and its companion `.wal` form one durable database. Keep both
files together when copying or moving a closed database. An alternating
checkpoint with unequal anchors requires its existing WAL even when empty.
Another process can acquire the file after the first owner and its remaining
transactions release it. See @ref storage_format for file admission and recovery.

| CLI action | Effect |
| --- | --- |
| SQL outside an explicit transaction | Execute one statement in autocommit mode. |
| `.begin` | Pin a snapshot and group subsequent statements into one explicit transaction. |
| `.commit` | Attempt to publish the transaction and end the CLI's explicit mode. |
| `.rollback` | Discard the private changes and return to autocommit. |
| `.consolidate` | In autocommit mode, consolidate eligible tables through an ordinary write transaction. |
| `.help` | Show the session commands without changing the transaction. |
| `.quit` or end of input | Close the session. An active transaction is rolled back and the process returns status 1. |

A failed SQL statement leaves earlier successful private writes available
to a later commit in that same transaction. The CLI remembers each reported
error and exits with status 1 even if later commands succeed. An output failure
ends dispatch and drops the open transaction's private work. Any commits that
already succeeded still stand. Check both process status and database state
before rerunning a failed script.

Redirected output preserves the bytes of a TEXT value, including any tabs or
newlines inside it. The C++ row API preserves cell boundaries and types.

## Read a related row and consolidate {#usage_join}

A lateral input can refer to a row from the join's left side. Here the query
looks up the next reading by its ID. LEFT JOIN preserves reading 2 when
reading 3 is missing.

```sh
build/glifistore "$scratch/readings.gsdb" <<'SQL'
SELECT r.id, d.next_amount FROM readings r LEFT JOIN LATERAL (SELECT n.amount AS next_amount FROM readings n WHERE n.id = r.id + 1) d ON TRUE ORDER BY r.id;
.consolidate
SELECT COUNT(*), SUM(amount) FROM readings;
.quit
SQL
```

The join prints `1` with `58`, then `2` with `NULL`. The aggregate still
prints `2` and `100`. Consolidation moves eligible rows into an immutable
column base for subsequent snapshots and records the layout for reopen.
See @ref database_schema for placement rules and @ref runtime_architecture
for supported execution paths.

The admitted join forms include INNER, LEFT, RIGHT, FULL and CROSS.
`ON` selects matches by predicate, `USING` compares named keys, and
`NATURAL` derives keys from common visible names. A dependent right-side
`LATERAL` can read supplying rows from its left in an admitted join.
RIGHT and FULL require that operand to be independent of that join's
left side. An outer join supplies NULL for the missing operand.
[JOIN rules](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/relational-joins.md) ·
[LATERAL scopes](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/sql-lateral.md)

## Embed the library {#usage_cpp}

Include `<glifistore/database.hpp>`, link CMake target `GlifiStore::Engine`
and use `find_package(GlifiStore CONFIG REQUIRED)` for the installed package.
Follow the [installation steps](https://github.com/gipidevdor/GlifiStore/blob/main/docs/development/building.md#use-the-package-in-an-application)
to build the [standalone example](https://github.com/gipidevdor/GlifiStore/tree/main/examples/quickstart).
It opens an in-memory database, binds the two invoice fields through `?`,
commits and reads back
`Invoices: 2, total: 50`.

@include main.cpp

### Choose the statement and owner {#usage_entry_points}

| Method on either owner | SQL input | Successful result |
| --- | --- | --- |
| `query` | One SELECT | Owned labels and rows in a @ref glifistore::QueryResult "QueryResult". |
| `query_pages` | One SELECT | A @ref glifistore::QueryPages "QueryPages" reader over the completed result. |
| `execute` | One supported statement | SELECT rows or a mutation count. |
| `execute_pages` | One supported statement | A page reader. A mutation supplies a count and an empty stream. |

Use a @ref glifistore::Database "Database" for a single call against the
committed view. A successful mutation has already committed. To group changes,
call @ref glifistore::Database::begin_transaction "begin_transaction()". The
@ref glifistore::Transaction "Transaction" sees its starting snapshot and its
own changes. Check `commit()` for the final outcome or call `rollback()` to
discard the changes.

Pass typed arguments to `execute` or pass a span of `glifistore::Value` to
either SQL entry point. Bindings fill positional `?` markers in order. A bound
string goes through the TEXT value path with the value's own length and type.
Identifiers and SQL syntax remain part of the SQL text. `query` accepts
`SELECT` only. See @ref api_database for the overloads and @ref database_schema
for supported scalar and key types.

Check each `Result<T>` before dereferencing it. A successful query owns
its rows and labels even after the snapshot, transaction
or database has been released. `Row::get<T>(ordinal)` checks the exact stored
type and returns a borrowed const reference through `cell->get()` after the
result succeeds. Keep the row alive at the same location and leave the cell
unchanged while using that reference. SQL NULL is a `std::monostate` in
`Value`. Use a value copy if the caller needs to keep the cell independently
of its row.

Keep each transaction on its calling thread. Concurrent application requests
can share one open `Database` and use distinct transactions. The runtime
holds immutable snapshots and serializes write publication. An unfinished
transaction releases its private work when its handle is destroyed.
See @ref runtime_architecture for the visibility timeline.

### Reuse or inspect a statement {#usage_prepared}

@ref glifistore::Database::prepare "Database::prepare" parses SQL once.
The @ref glifistore::PreparedStatement "PreparedStatement" owns the syntax and
holds no snapshot or file lock. Pass it to any of the four methods above.
Each call resolves names in its own catalog and checks the new parameters.

For a SELECT, `Database::explain` accepts text or a prepared statement. It
binds against a fresh committed view and returns one row per plan step.
It can read metadata but does not execute the query. A guarded probe describes
an available strategy. Only execution can tell you whether the key exists.
See the [plan fields and limits](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/client-semantics-v1.md#select-binding-and-strategy-inspection).

## Choose SQL windows and result batches {#usage_batches}

A SQL window limits the statement's output. `OFFSET … ROWS` skips filtered
rows or completed groups, and `FETCH FIRST … ROWS ONLY` caps the remaining
rows. `FETCH NEXT` uses the same count rule. Use a unique ORDER BY key or key
tuple when separate calls must follow one deterministic order. To continue
within one view under concurrent writes, run those calls in the same explicit
transaction.

For the file example, the following separate window queries return reading
1 and reading 2, respectively.

```sql
SELECT id, amount FROM readings ORDER BY id FETCH FIRST ROW ONLY;
SELECT id, amount FROM readings WHERE id > 1 ORDER BY id FETCH FIRST ROW ONLY;
```

In the second query, replace `1` with a positional `?` and bind the last
seen BIGINT key on each call. If no stable continuation key is available,
`ORDER BY id OFFSET 1 ROW FETCH NEXT ROW ONLY` illustrates a positional
window. The shape and ordering still govern how much work the engine
must complete before it can return a short window.

Use `query_pages` to pull batches from one completed SELECT on the
calling thread. Execution and its binding, work and output checks finish
before the reader is returned. Each successful `next()` owns up to 256
rows under a 2 MiB logical payload budget. An admitted row above the
budget is delivered alone. A failed pull keeps the current position. A
successful empty optional means the reader is finished.

The reader owns the result and can outlive its transaction or database.
The `columns()` span borrows its labels. File-backed output can live in
private scratch until pulled, while a memory database keeps its result in
memory. Mutation results from `execute_pages` have an affected-row count
and an empty row stream. The CLI uses this entry point and can report
an output or pull error after writing completed batches.
[Paged result model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-paged-statement-results.md)

Once all sessions have closed, remove just the two example files and their
empty scratch directory.

```sh
rm -- "${scratch:?}/readings.gsdb" "$scratch/readings.gsdb.wal"
rmdir -- "$scratch"
```

## Run file maintenance from C++ {#usage_maintenance}

### Verify or back up a file {#usage_backup}

Use @ref glifistore::Database::check_integrity "check_integrity()" to audit
the current committed generation. This can reconstruct every live row.
@ref glifistore::Database::backup_to "backup_to(path)" already performs this
audit. Choose a fresh name in a private directory and reserve the matching
`.wal` and `.tmp` names. Protect the backup as sensitive data, including
historical bytes. Writers wait for the backup to finish. Follow the
[restore drill](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/client-semantics-v1.md#restore-drill-and-reconciliation)
on a working copy of the complete pair.

### Consolidate rows and reuse pages {#usage_reclaim}

`Database::consolidate` prepares eligible tables and publishes their
placement changes together. Eligible BIGINT rows can occupy native column
segments. A checked durable row-backed placement retains the prior row and
key graph while advancing the logical prefix. For file-backed databases,
`DatabaseOptions::enable_paged_consolidation` opts into bounded grouping
for supported BIGINT NOT NULL shapes. Existing transactions retain their
prior view. [Placement model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-paged-consolidation.md)

`Database::reclaim_pages` returns the number of newly reusable file
pages certified by the V3 owner. An older pinned snapshot can make it
return `busy`. Later writes consume credits through their ordinary commit
path. See @ref storage_format for how they become durable.

Use `Database::release_unreachable_space()` when a file has many obsolete
row pages after consolidation. Close older snapshots first and let subsequent
ordinary commits advance both retained anchor slots. The operation performs a
checkpoint and verifies the two durable graphs under exclusive maintenance
ownership. It can take time proportional to the live content and fragmentation.
A supported filesystem can return physical blocks for the absent ranges.
The successful result counts submitted page addresses, including prior holes.
The file length, transaction generation and allocator credits stay the same.
A native deallocation or sync failure can leave a subset of dead ranges sparse.
A retry recomputes reachability. Unsupported filesystems and in-memory owners
report `unsupported`.

### Choose a checkpoint policy {#usage_checkpoint}

Call `checkpoint_if_needed(n)` to settle pending redo once there are at
least `n` physical records. Use a positive threshold. A successful `false`
means the count is below it. `try_checkpoint_if_needed(n)` tries each lock
once and can return `busy` before the work starts. Once admitted, either
method can block on I/O. Both skip scheduled sparse release.

For an owner that already calls @ref glifistore::Database::checkpoint,
set @ref glifistore::DatabaseOptions::checkpoint_release_interval to a
positive generation count. Zero leaves maintenance manual. For example, an
interval of 128 makes generation 128 eligible even when opening an existing
file. A successful pass at generation 150 next admits generation 278. The
first call after reopening starts the calculation from zero.

Choose an interval that accommodates a full traversal of both durable roots
under exclusive file access. Older snapshots defer the traversal while redo
retirement completes. Other errors surface through checkpoint and can follow
a successful redo sync. Retrying rebuilds the proof. A successful pass keeps
the earlier durable root available, so another publication may be necessary
before consolidated row pages can be released.

After a successful file sync, scheduled maintenance remembers a bounded set
of sparse ranges for this owner. An eligible retry still examines both roots,
then submits only the portions lacking a valid receipt. Reopening or reusing
addresses can require fresh requests. The explicit release method always
submits all eligible pages so its return value keeps the original meaning.

## Diagnose failures and choose the next action {#usage_errors}

Use @ref glifistore::ErrorCode "ErrorCode" to decide how to respond. The diagnostic
message can be empty if allocating it fails. For errors that identify a
source position, the offset counts bytes from the start of the SQL text,
starting at zero.

| What the caller observes | Appropriate next action |
| --- | --- |
| Syntax, argument, constraint or limit rejection during a statement | Fix the SQL or inputs, or split the work within the admitted budget. In an explicit transaction, decide whether to retain or roll back earlier private writes. |
| `busy` opening a file or acquiring a snapshot | Release the prior file owner or retry acquisition according to the application's bounded policy. |
| `cancelled` or `timed_out` from `query_with_admission` | The SELECT returned an error with no partial result. A fresh request can see a later snapshot. Review the @ref glifistore::ReadAdmission "stop token, deadline and execution checks" before retrying. |
| `conflict` at commit | The stale writer has rolled back. Begin a fresh transaction, read its dependencies again, and decide whether the application still wants to apply the change. |
| Known persistence rejection with an active C++ transaction | The public generation stays in place. Resolve the cause and retry the commit if appropriate, or roll back the retained private changes. A failed CLI `.commit` already ended that CLI transaction. |
| `indeterminate` after a source commit | Stop using the affected database. An active transaction can retain the file owner after the original handle is released. Roll back or destroy the remaining transaction handles, release the database, and reopen the same file pair. Inspect the recovered state before attempting the operation again. |
| `indeterminate` after backup installation | Quarantine the installed target and any remaining stage. Verify an isolated working copy of the complete pair. A destination sync failure can leave the source healthy. |
| `corruption` on open | Preserve the main file and WAL for diagnosis. Use a known-good copy or the documented recovery path for that failure. |

For a complete description of conflicts, errors and ownership see the
[client contract](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/client-semantics-v1.md).
The [SQL conformance guide](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/sql-conformance.md)
records the implemented subset and its limits.
