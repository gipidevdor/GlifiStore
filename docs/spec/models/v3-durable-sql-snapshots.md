# Durable SQL reads from every V3 generation

- Status [I] implemented and locally verified.
- Requirements GFS-FINAL-PAGED-HTAP-001, GFS-SQL-001 and GFS-TX-001.
- Decision [ADR 0055](../../adr/0055-durable-paged-sql-snapshots.md).
- Evidence [native durable paging](../../../engineering/evidence/native-v3-durable-page-execution-local-2026-12-12/README.md).
- Composition [V3 file root ownership](v3-file-root-ownership.md) and
  [paged scalar SELECT](v3-paged-select-execution.md).

The checked file owns the page root of the current committed generation.
An explicit file transaction retains a strong root pin. A checked
resident catalog can provide the same generation to an operator that
needs the existing resident representation.

| State and guard | Action | Result |
| --- | --- | --- |
| Open a durable handle | Recover admitted redo, check catalog metadata and enable the file's canonical epoch owner. | A checked append-only root can serve SQL. |
| Bind an eligible public query | Under the file mutex, pin the current epoch and evaluate with the checked cursor. | Reads target one exact committed generation, including after writes and after resident preparation. |
| Begin a durable transaction | Use the bounded immutable publication to retain the current epoch. Check health again after acquisition. | Later commits cannot change its read root. Acquisition can complete while the writer performs durable I/O. |
| Read in a transaction without private writes | Keep the pinned root for paged operators. When a resident operator needs rows, collect the statement's checked FROM and subquery names, reuse a checked catalog of the same generation if present, or recover only those tables. | Validation of selected rows and indexes precedes evaluation. The private read owner has no publication authority. |
| Need a resident catalog for the current root | Reuse the matching checked owner or recover and publish its view under the file mutex. | Successful recovery prepares the existing resident execution or write path. Failure leaves the paged root available. |
| Need a resident catalog for an earlier root | Read the retained epoch's graph through the same file with exact epoch checks, then validate the recovered catalog. | A private checked resident owner of the pinned generation, or the first reached failure. |
| Read after staging writes | Bind to the private transaction state. | The writer's own changes are visible alongside its retained base. |
| Attempt a commit | Check the observed table revisions against the current checked SQL generation and admit target pages through the file owner. | Conflict closes the transaction. A successful durable installation makes its target epoch readable. An indeterminate WAL outcome poisons the owner. |

File access, root selection and resident recovery share the commit mutex.
Immutable resident tables can be evaluated after releasing that mutex.
The native record reader checks into cursor-owned scratch before granting
a borrowing row view. Alternate reader callbacks keep the same reference,
role and page-budget checks. Each segment reader and its buffers borrow
the cursor's pinned epoch through the entire operation.
The commit path prepares all required owners before arming durable
publication. The writer attaches the already prepared file root to the
private publication node after a successful durable install. The public
root changes when that immutable node is published. The paged reader
borrows the file and keeps its root alive
through the entire SQL statement. A new durable generation can reuse
the existing checked resident view only if their generation numbers agree.
In-memory handles retain their ordinary immutable catalog publication.

Verify a bounded read immediately after a public write and after
resident preparation. Force a query to reach a bad unrelated page only
when its chosen operator needs it. Pin an old epoch across a newer
commit, use a resident operator on the old epoch and verify exact old
rows, then use an eligible paged query again. Verify conflicts,
read-your-writes, rollback, poison, and the snapshot cap at its authority.

The root pin costs constant retained SQL state per transaction plus the
file's bounded registry for distinct roots. A paged scan bounds its
input by the cursor and executor budgets. A resident read traverses the
checked catalog names and decodes the reached tables. Its privately
recovered rows and indexes occupy space proportional to those inputs.
General write preparation still uses a checked complete SQL catalog.
