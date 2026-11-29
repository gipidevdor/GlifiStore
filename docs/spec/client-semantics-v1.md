# C++ API and transaction semantics v1

This specification covers the relational prototype. The old TCP protocol and client
SDK semantics are retired by [ADR 0001](../adr/0001-relational-htap-reset.md).

## Ownership and failures

The public include is `<glifistore/database.hpp>` and the namespace is `glifistore`.
Fallible operations return `Result<T>` (`std::expected<T, Error>`). Results own row
values; they do not borrow storage pages or the caller's SQL text. Standard memory
allocation failures can still throw; a Result API is not a blanket no-throw promise.

Errors distinguish syntax, unsupported operations, invalid arguments, constraints,
write conflicts, I/O, corruption, busy files, bounds, closed transactions and
indeterminate outcomes. A conflict means the optimistic write snapshot cannot be
committed. An indeterminate persistence error requires reopen/reconciliation; retry
must not assume the first commit rolled back.

A database file has a single live owning handle/process through the storage lock.
Applications needing concurrent work share one open database and use distinct
transactions. Transactions themselves are thread-confined unless documented otherwise.

Database filenames conventionally use `.gsdb`; the separate WAL appends `.wal`.
`:memory:` opens an independent nonpersistent database. File extension alone is not
authority: the versioned file magic and checksums determine whether a file is valid.

## Parameter binding

`execute` accepts typed scalar arguments or a range convertible to
`std::span<const Value>`, including `vector<Value>`, arrays and mutable/const spans.
`query` accepts the span form. The variadic overload is constrained to supported
scalar types so it cannot capture an entire parameter range as one value.

Signed integer parameters map to BIGINT. Unsigned integers map to BIGINT only when
they fit in `int64_t`; larger values return `invalid_argument`, without Boolean
conversion or truncation. Boolean arguments remain Boolean. Floating arguments map
to DOUBLE and non-finite values are rejected by execution. Text parameters are
bounded to 1 MiB; null C string pointers and `nullptr` bind SQL NULL. C string
arguments must designate valid null-terminated storage accessible through the
bounded scan. A binding error leaves the statement unapplied.

## Snapshots and commits

A transaction pins the committed generation present when it begins. Its own changes
are visible to it. Other commits do not change its snapshot. Commit publishes one
new generation after the persistence boundary succeeds. An unfinished transaction
rolls back when destroyed; rollback discards private state and does not write a
compensating transaction.

The baseline conflict unit is the whole catalog: a writer whose starting generation
has changed is rejected even if the concurrent change affects another table. This
is intentionally conservative and has different throughput characteristics from
record-level MVCC. No claim of enterprise concurrency follows from immutable
snapshots alone. Read-only transactions must not manufacture a new write generation.
Successful commit, conflict rollback and explicit rollback release snapshot and
database ownership. Keeping an inactive transaction handle alive therefore does
not by itself retain an old generation or the file lock. Result rows remain owning
values independent of transaction lifetime.

## SQL subset

The initial frontend supports one statement per parse: CREATE TABLE, INSERT VALUES,
SELECT, UPDATE and DELETE, with a bounded subset of expressions, WHERE and GROUP BY.
SUM and COUNT are initial aggregates. Positional `?` parameters carry typed values;
bind count and type mismatches are errors. Identifiers are case-folded in the
unquoted subset; string literals preserve their contents.

Types initially include BIGINT/INTEGER, DOUBLE/REAL, TEXT/VARCHAR and BOOLEAN.
NULL is a distinct value with SQL-style three-valued expression semantics where
implemented. Primary keys are non-null and unique. Unsupported SQL must fail
explicitly rather than being partially executed or silently reinterpreted. Exact
DECIMAL, DATE/TIMESTAMP, joins, subqueries, foreign keys, window functions and a full
SQL compatibility claim are deferred.

ROW, COLUMN and HYBRID are physical intent metadata. AUTO must return unsupported
until the policy and migration protocol are implemented. A single statement is
atomic: a validation error on a later row cannot retain earlier rows from that
statement inside the transaction.

## Scope limits

The engine uses bounded input, catalog/snapshot sizes and parser recursion. These
bounds are prototype resource controls, not a multi-tenant admission system.
The independent [Foundation pager](pager-foundation.md) and its buffer pool are
verified separately; the SQL engine does not yet use them as its persistence path.
Result ordering is unspecified without an implemented ORDER BY contract. Do not
infer a stable row order or index use from a particular execution.
