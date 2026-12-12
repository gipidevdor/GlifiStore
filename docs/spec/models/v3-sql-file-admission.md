# V3 SQL file admission and row identity

- Status [I] implemented and locally verified on macOS arm64.
- Requirement GFS-STORAGE-001.
- Evidence [native public SQL cutover](../../../engineering/evidence/native-v3-sql-cutover-local-2026-12-11/README.md).
- Decision [ADR 0048](../../adr/0048-v3-sql-cutover.md).

File-backed SQL statements and memory-only SQL statements use the same
typed binder, publication rules, memory indexes and checked row owners.
The file-backed publication additionally requires one checked V3 commit.
The SQL layer never uses an encoded byte offset as a row identity.
A keyed read can use the current typed memory index whose witness
belongs to the same table and row generation as its input.

| Event | Guard and action | Outcome |
| --- | --- | --- |
| Query against a retained SQL view | Resolve the ordinary typed plan and use only key witnesses belonging to that view. | Return the ordinary rows and diagnostic order. |
| Delete compresses live rows | Copy surviving row IDs in the exact encounter order into private staging. Retain the former identity high-water even when the last row is deleted. | Publish only when the row data and identity sequence agree. A failed stage leaves the preceding view intact. |
| Catalog admission | Validate the logical shape, keys and cell accounting before preparing V3 publication. | Return the checked resident extent or the first selected failure. |
| Open an unsupported file format | Check the file envelope before any WAL open or write. | Reject with main and WAL unchanged. |

Each touched row ID can be resolved once and emitted once during a
delete. A contiguous live sequence uses inline coordinates. A gapped
sequence can use up to one run descriptor per surviving row. Each
descriptor holds the first visible ordinal and its stable RowId.
The pinned generation owns the old structure throughout rollback and publication.

Keep tests for typed key resolution, ordinary diagnostic ordering,
allocation failure, consolidated rows, conflicts, durable restart and
fail-closed file admission on their replacement paths.
