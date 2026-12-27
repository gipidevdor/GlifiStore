# Public SQL publication through V3

- Status [I] implemented and locally verified on macOS arm64.
- Requirement GFS-STORAGE-001.
- Evidence [native public SQL cutover](../../../engineering/evidence/native-v3-sql-cutover-local-2026-12-11/README.md).
- Decisions [ADR 0048](../../adr/0048-v3-sql-cutover.md) and
  [ADR 0055](../../adr/0055-durable-paged-sql-snapshots.md).

## Authority and states

The public file API holds one checked V3 owner. Each admitted committed
generation publishes a retained root for SQL reads. Durable transactions
prepare changed tables in private pages under the retained generation.
The two page owners use the ordinary binder and typed comparisons. The
writer mutex protects file reads, the generation check and publication.
[Snapshots](v3-durable-sql-snapshots.md) · [Private writes](v3-private-paged-sql.md)

| State and guard | Action | Result |
| --- | --- | --- |
| Opening a path | Admit the V3 owner and complete its checked redo. Check catalog metadata and retain the root epoch. Earlier envelopes reject before WAL admission. | A retained catalog root or a recoverable open rejection. |
| Admitted paged reader | Retain the checked epoch and read the reached table pages under the file owner. An explicit transaction records its table dependency. | One complete result or the first reached failure. |
| Prepare a write | Check the retained catalog's logical dimensions. Bind and evaluate the statement against private pages or the retained root. Prepare successor rows and their exact key proof before changing the private view. | Successful private statement or first statement error. |
| Private, commit | Under the writer mutex, validate observed table revisions and rebase disjoint writes. Prepare one V3 target from the final table states and prepare immutable publication before WAL arm. | A known rejection leaves the private state retryable. A dependency conflict closes it. |
| Armed, V3 commit | The paged file publishes the complete target under the ordinary WAL contract. | Publish the SQL catalog without allocating after success. On uncertainty, poison the owner, close the writer and require recovery. |
| Consolidate | Prepare placement from checked private groups. Admit supported physical BIGINT blocks and update their directory through the same file commit. | One unambiguous layout for subsequent recovery. Pinned readers keep their earlier view. |

## Ordered row identities

A file table's run mapping relates each SQL encounter ordinal to an immutable
positive RowId in increasing order. Dense identities occupy only the inline
first coordinate. A gap starts a new run, addressed by its first ordinal.
Appending assigns exactly consecutive IDs after the retained high water.
Deleting a row preserves every surviving identity and the high water. Column
placement alone has no effect on row identity. In-memory-only tables do not
allocate or update this mapping.

Bounds use the admitted table row count and 64-bit high water. A paged
reader uses the stable identities in checked directory locators. Private
row frames preserve each live identity through preparation. A rejected
operation cannot publish a partially updated directory.
Append with a contiguous last run and no detach takes constant time.
A new run costs amortized constant time under a private owner and copies only
the existing run records if shared. Single erasure and detachment take time
and space linear in the number of runs, with no row or cell reads.
A direct ordinal lookup uses a logarithmic search in the run boundaries.
The complete file publication and replay bounds are governed by the V3 file
and the native table-plan contracts.

Verify a fresh V3-only public file, exact typed results and constraint
outcomes after reopen, deferred descendant failure, private views of older
epochs, disjoint and conflicting commits, stable surviving RowIds,
consolidation/reopen and armed faults through the replacement owner.
