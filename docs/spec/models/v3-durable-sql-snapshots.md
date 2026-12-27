# Durable SQL reads from every V3 generation

- Status [I] implemented and locally verified.
- Requirements GFS-FINAL-PAGED-HTAP-001, GFS-SQL-001 and GFS-TX-001.
- Decision [ADR 0055](../../adr/0055-durable-paged-sql-snapshots.md).
- Evidence [native durable paging](../../../engineering/evidence/native-v3-durable-page-execution-local-2026-12-12/README.md).
- Composition [V3 file root ownership](v3-file-root-ownership.md),
  [paged scalar SELECT](v3-paged-select-execution.md) and
  [private paged SQL transactions](v3-private-paged-sql.md).

The checked file owns the page root of the current committed generation.
An explicit file transaction retains a strong root pin. Changed tables own
private checked row frames for SQL reads and subsequent statements.

| State and guard | Action | Result |
| --- | --- | --- |
| Open a durable handle | Recover admitted redo, check catalog metadata and enable the file's canonical epoch owner. | A checked append-only root can serve SQL. |
| Bind an eligible public query | For an autocommit SELECT, admit a cache lane and shared file access before pinning the current publication. Preserve an explicit transaction's prior pin. | Reads target one exact committed generation, including after writes. |
| Begin a durable transaction | Use the bounded immutable publication to retain the current epoch. Check health again after acquisition. | Later commits cannot change its read root. Acquisition can complete while the writer performs durable I/O. |
| Read in a transaction without private writes | Resolve the statement's checked FROM and subquery names under the retained root. Use cursor reads and private operator pages. | Validation of selected rows and indexes precedes their use. Private read storage has no publication authority. |
| Prepare a durable mutation | Check catalog dimensions and affected rows under the retained epoch. Bind one candidate table through the private mutation operator. | The transaction keeps its preceding view until the new candidate passes the statement's checks. |
| Read after staging writes | Resolve changed names against the transaction's private page owners and other names under its retained root. | The writer's own changes are visible alongside its retained base. |
| Attempt a commit | Check the observed table revisions against the current checked SQL generation and admit target pages through the file owner. | Conflict closes the transaction. A successful durable installation makes its target epoch readable. An indeterminate WAL outcome poisons the owner. |

File access uses the shared read and exclusive mutation modes of the
commit mutex under the [concurrent V3 SELECT](v3-concurrent-select.md) model.
Root publication and private durable preparation retain exclusive file access.
The separate writer mutex spans preparation and publication. Prepared
[durable transfers](v3-durable-read-overlap.md) may release the file gate
when their destination proof preserves every readable pinned root.
The native record reader checks into cursor-owned scratch before granting
a borrowing row view. Alternate reader callbacks keep the same reference,
role and page-budget checks. Each segment reader and its buffers borrow
the cursor's pinned epoch through the entire operation.
The commit path prepares all required owners before arming durable
publication. The writer attaches the already prepared file root to the
private publication node after a successful durable install. The public
root changes when that immutable node is published. The paged reader
borrows the file and keeps its root alive through the entire SQL statement.
In-memory handles use their ordinary immutable catalog publication.

Verify a bounded read immediately after a public write. Force a query to
reach a bad unrelated page only when its chosen operator needs it. Pin an
old epoch across a newer commit and read its exact old rows. Verify
conflicts, read-your-writes, rollback, poison and the snapshot cap at its
authority.

The root pin costs constant retained SQL state per transaction plus the
file's bounded registry for distinct roots. A paged scan bounds its input
by the cursor and executor budgets. The private transaction's row pages
follow the storage and admission bounds of its mutation operator.
