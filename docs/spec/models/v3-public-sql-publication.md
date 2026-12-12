# Public SQL publication through V3

- Status [I] implemented and locally verified on macOS arm64.
- Requirement GFS-STORAGE-001.
- Evidence [native public SQL cutover](../../../engineering/evidence/native-v3-sql-cutover-local-2026-12-11/README.md).
- Decisions [ADR 0048](../../adr/0048-v3-sql-cutover.md) and
  [ADR 0055](../../adr/0055-durable-paged-sql-snapshots.md).

## Authority and states

The public file API holds one checked V3 owner. Each admitted committed
generation publishes a retained root for
[paged SQL reads](v3-durable-sql-snapshots.md). Resident reads can prepare
their own selected source tables. General write preparation can recover
the complete SQL catalog of the transaction's generation. Both views
use the ordinary binder and typed comparisons. The writer mutex
protects file reads, checked recovery, the generation check and
publication.

| State and guard | Action | Result |
| --- | --- | --- |
| Opening a path | Admit the V3 owner and complete its checked redo. Check append-only catalog metadata and retain the root epoch. Other admitted root shapes enter through full SQL catalog recovery. Earlier envelopes reject before WAL admission. | Cold or resident catalog, or a recoverable open rejection. |
| Admitted paged reader | Retain the checked epoch and read the reached table pages under the file owner. An explicit transaction records its table dependency. | One complete result or the first reached failure. |
| Resident operation | Reuse a checked SQL view of the same generation or reconstruct a private view from its exact epoch. Scope a read to the statement's named inputs. General writes validate the complete catalog. | A checked view of the same generation. Rejection leaves the retained root available. |
| Resident, statement | Bind and evaluate against the transaction's private or pinned catalog. Prepare any new row coordinates before editing a shared owner. | Successful private statement or first statement error. |
| Private, commit | Under the writer mutex, validate observed table revisions and rebase disjoint writes. Prepare one V3 target from the final table states and prepare immutable publication before WAL arm. | A known rejection leaves the private state retryable. A dependency conflict closes it. |
| Armed, V3 commit | The paged file publishes the complete target under the ordinary WAL contract. | Publish the SQL catalog without allocating after success. On uncertainty, poison the owner, close the writer and require recovery. |
| Resident, consolidate | Build column owners privately. Admit supported physical BIGINT blocks and update their directory through the same file commit. | One unambiguous layout for subsequent recovery. Pinned readers keep their earlier view. |

## Ordered row identities

A file table's run mapping relates each SQL encounter ordinal to an immutable
positive RowId in increasing order. Dense identities occupy only the inline
first coordinate. A gap starts a new run, addressed by its first ordinal.
Appending assigns exactly consecutive IDs after the retained high water.
Deleting a row preserves every surviving identity and the high water. Column
placement alone has no effect on row identity. In-memory-only tables do not
allocate or update this mapping.

Bounds use the admitted table row count and 64-bit high water. A paged
reader uses the stable identities in checked directory locators. Resident
recovery reads the same RowIds in directory order and validates each new
run before adding it. A rejected operation cannot publish a partially
updated map.
Append with a contiguous last run and no detach takes constant time.
A new run costs amortized constant time under a private owner and copies only
the existing run records if shared. Single erasure and detachment take time
and space linear in the number of runs, with no row or cell reads.
A direct ordinal lookup uses a logarithmic search in the run boundaries.
The complete file publication and replay bounds are governed by the V3 file
and the native table-plan contracts.

Verify a fresh V3-only public file, exact typed results and constraint
outcomes after reopen, deferred descendant failure, resident conversion of
the same epoch, disjoint and conflicting commits, stable surviving RowIds,
consolidation/reopen and armed faults through the replacement owner.
