# Public SQL publication through V3

- Status [I] implemented and locally verified on macOS arm64.
- Requirement GFS-STORAGE-001.
- Evidence [native public SQL cutover](../../../engineering/evidence/native-v3-sql-cutover-local-2026-12-11/README.md).
- Decision [ADR 0048](../../adr/0048-v3-sql-cutover.md).

## Authority and states

The public file API holds one checked V3 owner and the committed SQL
catalog reconstructed from that owner's root. All SQL operations share
the ordinary binder, typed comparisons and transaction state. The SQL
catalog in memory has no independent durable authority. The writer
mutex protects the sole generation check and publication.

| State and guard | Action | Result |
| --- | --- | --- |
| Opening a path | Admit and recover the V3 owner, reconstruct the checked SQL catalog and prepare its immutable publication. Earlier envelopes reject before WAL admission. | Healthy catalog or recoverable open rejection. |
| Healthy, statement | Bind and evaluate against the transaction's private or pinned catalog. Prepare any new row coordinates before editing a shared owner. | Successful private statement or first statement error. |
| Private, commit | Under the writer mutex, validate observed table revisions and rebase disjoint writes. Prepare one V3 target from the final table states and prepare immutable publication before WAL arm. | A known rejection leaves the private state retryable. A dependency conflict closes it. |
| Armed, V3 commit | The paged file publishes the complete target under the ordinary WAL contract. | Publish the SQL catalog without allocating after success. On uncertainty, poison the owner, close the writer and require recovery. |
| Healthy, consolidate | Build the existing column owners privately. Publish their SQL layout and row contents through the same file commit. | One unambiguous layout on reopen and pinned readers keep their earlier owner. |

## Ordered row identities

A file table's run mapping relates each SQL encounter ordinal to an immutable
positive RowId in increasing order. Dense identities occupy only the inline
first coordinate. A gap starts a new run, addressed by its first ordinal.
Appending assigns exactly consecutive IDs after the retained high water.
Deleting a row preserves every surviving identity and the high water. Column
placement alone has no effect on row identity. In-memory-only tables do not
allocate or update this mapping.

Bounds use the admitted table row count and 64-bit high water. Recovering a
table reads its RowIds in directory order and validates each new run before
adding it. A rejected operation cannot publish a partially updated map.
Append with a contiguous last run and no detach takes constant time.
A new run costs amortized constant time under a private owner and copies only
the existing run records if shared. Single erasure and detachment take time
and space linear in the number of runs, with no row or cell reads.
A direct ordinal lookup uses a logarithmic search in the run boundaries.
The complete file publication and replay bounds are governed by the V3 file
and the native table-plan contracts.

Verify a fresh V3-only public file, exact typed results and constraint outcomes
after reopen, disjoint and conflicting commits, stable surviving RowIds,
consolidation/reopen and armed faults through the replacement owner.
