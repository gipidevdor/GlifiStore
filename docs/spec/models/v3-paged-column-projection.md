# Projected reads from dense V3 column segments

- Status [I] implemented cursor. SQL binding has separate acceptance obligations.
- Requirements GFS-SQL-001 and GFS-STORAGE-001.
- Composition [checked V3 table source](v3-paged-table-read.md),
  [BIGINT segments](v3-durable-column-segments.md) and
  [borrowed SELECT inputs](borrowed-select-input.md).

The table cursor can own an immutable list of distinct source ordinals in
increasing order. Each projected result owns precisely the values in that
list, in list order. It exposes no cells for other source ordinals. The
executor binds each expression or direct column access to a list position
before choosing the projected cursor. The cursor's source remains one pinned
table and read epoch.

| State and guard | Action | Result |
| --- | --- | --- |
| Fresh, durable column manifest and schema containing only BIGINT NOT NULL | Check the supplied ordinal list against the full schema. Take a private copy without starting traversal. | One prepared compact projection. A rejected request leaves the cursor fresh. |
| Prepared, reached segment locator | Resolve the exact directory coordinate, RowId and version. Visit requested columns in increasing order and verify each reached column page and block. | One private row containing the requested cells. An empty list still checks the locator witness. |
| Prepared, reached row-backed locator | Use the ordinary checked row decoder and retain only the requested cells. | The same compact output form for delta rows and newer row-backed replacements. |
| Complete private cells | Apply the same row, logical cell and full row byte limits as the ordinary dense BIGINT path. | One owning result row or the selected rejection. |
| Rewind admitted for the pinned table | Restart the checked directory traversal and retain the immutable ordinal list. | A fresh scan with the same projection and remaining physical read budget. |
| End or first reached failure | Release the directory traversal. A rejected read releases its private row. | End or a recoverable error with no partially exposed row. |

The fixed schema proves that a valid source row consumes nine catalog bytes
for every source column. The logical charge is based on the full schema
width. Output accounting uses the actual selected cells. Logical work and
SQL error order continue to belong to the ordinary binder and scalar
operators. An unread column block remains outside the physical read
contract for this operation. The ordinary route checks all cells of an
inline or overflow row record. Other schema domains and shapes that cannot
prove exact expression dependencies retain their existing reader.

For table width `C`, selected width `K`, visited rows `R` and
`P` newly reached physical pages, the dense segment path uses
`O(K + R + R*K)` scalar cursor work plus admitted page and tile decoding.
Prepared and owned output space is `O(K)` per item. Column caches retain
only the reached columns under the segment's page and decoded tile bounds.
On a row-backed locator, decoding and full row admission also take the
ordinary per-row I/O and value work. Both paths use the same ordinal order.

Verify unsorted, repeated and out-of-range binding attempts, exact compact
cells, prior output ownership after rewind, mixed placements, an empty
selection, a reached invalid witness and the full-width byte limit on a
projected row. Compare a fault in an unreachable column with the ordinary
reader's reached diagnostic.
