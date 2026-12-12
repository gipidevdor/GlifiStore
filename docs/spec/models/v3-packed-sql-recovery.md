# Packed V3 SQL recovery

- Status [I] implemented and locally exercised.
- Requirement GFS-FINAL-PAGED-HTAP-001.
- Composition [SQL catalog recovery](v3-sql-catalog-recovery.md),
  [checked typed records](v3-row-values.md) and [delta layouts](delta-row-directory.md).
- Evidence [native V3 storage comparison](../../../engineering/evidence/native-v3-storage-gaps-local-2026-12-12/README.md).

The logical operator reconstructs the checked SQL row at its stable RowId.
It retains a present signed BIGINT exactly and admits NULL only in the
original nullable domains. The packed route applies only to schemas that
were checked by the V3 schema reader and for which the existing delta
format excludes every non-BIGINT or nullable column. It borrows the exact
record slot selected by the same graph verifier as the ordinary route.

| State and guard | Action | Result |
| --- | --- | --- |
| Bound schema, matching inline extent and budget | Validate the existing prefix and all typed BIGINT tags, then load exact signed little-endian lanes into one bounded scratch row. | The ordinary checked values, unboxed. |
| Bound schema, different carrier, extent, tags or row budget | Discard the scratch prefix and run the existing row decoder on the same bytes. | The existing overflow or malformed-row diagnostic in its original order, or its checked values. |
| Checked values and row, cell, byte and identity admission | Append packed integers to the original private delta or consolidated column owners. | Same visible row, ordinal and reachability proof. |
| Checked native consolidated row | Stage it in one exact row-major tile of at most 64 rows and 8,192 cells. Flush a full tile or the last partial tile to each column's disjoint contiguous output interval in encounter order. | Same dense columns. No read can observe a partly assembled segment. |
| Consolidated prefix released for index admission | Merge extrema, modular sums and NULL facts from the exact per-column tile subsequences or finish the ordinary fold for mixed schemas. | Same per-column witnesses and segment extent. |

The row kernel decodes the canonical stream and writes at most the
maximum number of cells in an inline BIGINT row. Each output cell is independently
checked against its tag, and rejection writes at most a private prefix.
No V3 bytes or accepted logical constraints change. Invalid input
preserves the generic decoder’s first diagnostics through fallback.
The packed-to-owning installation has no boxed row allocation or
cell-wise logical byte recount. Each valid row has one copy into the
delta or two copies through the consolidated tile. Contiguous tile
writes and folds keep the additional data movement within a bounded
scratch and the written output prefix.

Runtime cost for a valid row is linear in its columns and at least the
input bytes and output integers. A failed speculative attempt and scalar
fallback read at most two passes over the inline record. The auxiliary
row footprint is bounded by the maximum inline BIGINT row and the
private tile. Dense consolidated columns reserve their checked prefix extent,
with retained native values bounded by the existing global cell cap.
A remaining streaming or lazy SQL owner has independent obligations.
Optimize only paired native Release measurements that cover identical
file bytes, reopened query results, tails and mixed-layout fallback.

The [row codec tests](../../../tests/paged_row_values_tests.cpp) check exact
signed lanes, unaligned extents, short and maximum widths, malformed
trailing tags and a competing byte-limit error. The
[catalog tests](../../../tests/paged_catalog_reader_tests.cpp) exercise
complete and short consolidated tiles, an appended delta, bound witnesses
and mixed typed records through the checked file and SQL entry points.
