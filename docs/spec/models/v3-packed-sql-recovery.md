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
| Bound consolidated prefix with space in its tile | Decode directly into the next unadmitted tile row. After the row, cell, byte and identity checks, settle the tile row. Flush a full tile or the last partial tile to each column's disjoint contiguous output interval in encounter order. | Same dense columns. No read can observe a partly assembled segment. |
| Bound packed delta at a block boundary | Decode into the bounded scratch row. After row, cell, byte and identity admission, prepare the writable owner and seed its first row. Borrow the remaining unadmitted slots of that block. | One private row committed and one checked block cursor. |
| Bound packed delta with a live cursor | Decode into the next unadmitted slot. Apply the same shape, byte and identity checks before advancing the private delta count and the cursor by one row. | Same visible row, ordinal and reachability proof. No per-row block lookup or copy within the admitted tail. |
| A typed decode cannot admit its input | Drop any borrowed delta tail before running the ordinary codec and append. A partially overwritten cell is outside the visible prefix. | The ordinary outcome at the same row. |
| Consolidated prefix released for index admission | Merge extrema, modular sums and NULL facts from the exact per-column tile subsequences or finish the ordinary fold for mixed schemas. | Same per-column witnesses and segment extent. |

The row kernel decodes the canonical stream and writes at most the
maximum number of cells in an inline BIGINT row. Each output cell is independently
checked against its tag, and rejection writes at most a private prefix.
The directory stays under the exclusive recovery owner while the cursor
borrows its block. Each slot spans exactly the bound width and no live
cells. The cursor cannot copy or move. It drops the borrow before the
ordinary append, table changes or index verification. The boundary row
decodes before block allocation, with the original budget and identity
checks in front of allocation. Any later decode writes only private
unadmitted slots, so a failed shape, byte or identity check still leaves
the previously admitted prefix intact. A failed typed decode replays the
same bytes through the ordinary codec and preserves its first diagnostic.

Each accepted delta row either decodes straight into its own slot or
copies once at an allocation boundary. The consolidated fast path decodes
directly into the tile of at most 64 rows and 8,192 cells, and transfers the
cells once to their final columns. The exact stream and all on-disk bytes
stay the same.

For `R` valid rows of width `C`, the codec uses `O(R C)` time with a
lower bound from their input bytes and materialized integers. On the
native delta route there is one block preparation and one `O(C)` copy per
packed block or restart after the ordinary route. At most one allocation
boundary is admitted for each settled row. Fragmented stable RowIds have
the original identity admission cost. A failed speculative attempt and
scalar fallback read at most two passes over a matching inline record.
The extra footprint consists of the existing bounded scratch row and tile
plus one borrowed span. Dense consolidated columns reserve their checked
prefix extent, with retained native values bounded by the existing global
cell cap. The paged walker keeps its original read order and I/O bounds.
A remaining streaming or lazy SQL owner has independent obligations.
Optimize only paired native Release measurements that cover identical
file bytes, reopened query results, tails and mixed-layout fallback.

The [row codec tests](../../../tests/paged_row_values_tests.cpp) check exact
signed lanes, unaligned extents, short and maximum widths, malformed
trailing tags and a competing byte-limit error. The
[catalog tests](../../../tests/paged_catalog_reader_tests.cpp) exercise
complete and short consolidated tiles, an appended delta, bound witnesses
and mixed typed records through the checked file and SQL entry points.
Exercise packed block boundaries, early and late rejected cells, competing
record and shape failures, and exact SQL order and summaries after reopen.
