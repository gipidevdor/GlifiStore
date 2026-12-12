# Paged V3 autocommit DELETE

- Status [P] reviewed for implementation.
- Requirements GFS-SQL-001, GFS-TX-001 and GFS-FINAL-PAGED-HTAP-001.
- Decision [ADR 0059](../../adr/0059-v3-paged-delete.md).
- Composition [checked table cursor](v3-paged-table-read.md),
  [durable SQL snapshots](v3-durable-sql-snapshots.md) and
  [private commit staging](v3-private-commit-staging.md).

The logical operator binds the ordinary DELETE predicate against one
typed schema and keeps each row where the predicate yields FALSE or NULL.
An omitted WHERE selects every live row. SQL binding, parameter
admission, work charges and first evaluation failure use the same
functions as ordinary DELETE. Each checked storage fault precedes the
evaluation of the row it supplies.

| State and guard | Action | Result |
| --- | --- | --- |
| Durable autocommit, root still current under the file mutex | Admit bound values and verify the named table's metadata and effective schema. Admit unconditional deletion for any readable layout. A filtered deletion admits row-backed tables with no primary key. | One private predicate evaluation or ordinary transaction preparation if the owner or shape chooses that route. |
| Evaluating in encounter order | Read one checked row, charge the original predicate work, and record the selection for a filter. An unconditional deletion retains only the count. Observe the final parameter count before preparing successor images. | Exact affected-row count with an optional bounded selection bitmap, or the first SQL or reached page error. |
| Preparing successor | Repeat the checked locator order under the same retained root. Keep the original qualifying record references and row versions. Rebuild the row directory when a row was removed. Advance the table revision and preserve its schema, high water and storage mode. Set its consolidated prefix to zero. | Private canonical descriptor and roots with checked frame allowance. The other tables retain their original descriptor references. |
| Selected root still current, all private successors staged | Prepare its public epoch node and publish through the ordinary V3 WAL and anchors. | Confirmed target or indeterminate failure under the existing poison contract. |
| Confirmed target | Drop the cached resident generation. Expose the prepared successor root without allocation. | New SQL acquisitions observe the target. Older readers retain their original views. |
| An older resident writer next commits | Verify the current root's resident view under the file mutex before existing dependency checks. | Existing same-table conflict and disjoint-table rebase results. |

A no-op miss advances the table revision through the same commit
authority. The stored RowId high water and all surviving RowIds remain
unchanged. Unreachable records stay physically intact while earlier
epochs can read them. Reclamation uses its separate authority. Read
and expression failures discard the entire private result and leave
main and WAL unchanged.
An unconditional deletion removes the directory, physical key root and
segment manifest together. It verifies all reached record data and leaves
irrelevant index descendants outside its read set.

For `N` reached rows, `P` reached pages, `V` decoded bytes and `S`
survivors, predicate work is the original ordered work with `O(P + V)`
logical input transfer. The mask retains at most one bit per admitted
row up to the million-row cap. Directory construction uses one leaf
buffer and one fence per emitted leaf. The immutable page-image sink
retains at most its fixed resident prefix and spills admitted excess
frames to the private stage. All table metadata and emitted frame
counts carry their existing caps. A miss can preserve its existing
directory without the second traversal.

Verify typed filters, NULL, unconditional removal, empty and missing
tables, final parameter and competing row errors, preserved surviving
RowIds and later append after deletion, revision changes on misses,
same-table conflict and disjoint rebase, old snapshots, and recovery
to the entire old or target generation.
