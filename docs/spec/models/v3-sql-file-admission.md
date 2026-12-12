# V3 SQL file admission and row identity

- Status [I] implemented and locally verified on macOS arm64.
- Requirement GFS-STORAGE-001.
- Evidence [native public SQL cutover](../../../engineering/evidence/native-v3-sql-cutover-local-2026-12-11/README.md).
- Decisions [ADR 0048](../../adr/0048-v3-sql-cutover.md) and
  [ADR 0052](../../adr/0052-v3-paged-sql-read.md).

File-backed and memory-only SQL statements use the same typed binder and
publication rules. The file-backed writer publishes through one checked
V3 commit. A keyed reader uses a checked index and directory in its
[retained root](v3-durable-sql-snapshots.md), or a memory-index witness that
belongs to the same table and generation as its resident input. Stable
RowIds identify SQL rows. Encoded byte offsets locate their physical data.

| Event | Guard and action | Outcome |
| --- | --- | --- |
| Open an append-only V3 file | Check the envelope, checked redo and catalog metadata. Retain the admitted root epoch. | The SQL handle can read supported shapes from checked pages after open and after later publication. |
| Query against a retained SQL view | Resolve the ordinary typed plan and use key witnesses belonging to that view. | Return owning rows or the first checked failure reached by the chosen path. |
| Delete compresses live rows | Copy surviving row IDs in the exact encounter order into private staging. Retain the former identity high-water even when the last row is deleted. | Publish only when the row data and identity sequence agree. A failed stage leaves the preceding view intact. |
| Resident catalog admission | Recover the selected source tables for a read or a full checked catalog for general writes. Validate the candidate's logical shape, keys and cell accounting before preparing V3 publication. | Return the checked resident extent or the first selected failure. |
| Open an unsupported file format | Check the file envelope before any WAL open or write. | Reject with main and WAL unchanged. |

Each touched row ID can be resolved once and emitted once during a
delete. A contiguous live sequence uses inline coordinates. A gapped
sequence can use up to one run descriptor per surviving row. Each
descriptor holds the first visible ordinal and its stable RowId.
The pinned generation owns the old structure throughout rollback and publication.

Keep tests for typed key resolution, ordinary diagnostic ordering,
allocation failure, consolidated rows, conflicts, durable restart and
fail-closed file admission on their replacement paths.
