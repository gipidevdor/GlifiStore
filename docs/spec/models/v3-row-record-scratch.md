# V3 row record scratch

- Status [I] implemented with native byte equivalence for the private bulk writer.
- Evidence [canonical native file comparisons](../../../engineering/evidence/native-v3-cross-paths-local-2026-12-12/writer/oracle.log).
- Requirement GFS-STORAGE-001.
- Composition [SQL catalog publication](v3-sql-catalog-publication.md),
  [row pages](v3-row-pages.md), [typed row values](v3-row-values.md) and
  [row-directory packing](v3-row-directory-packing.md).
- Witnesses [row codec](../../../tests/paged_row_values_tests.cpp) and
  [mixed physical page](../../../tests/paged_catalog_writer_tests.cpp).

The private writer stages one ordered sequence of row records for the current
record page. Every entry has the checked RowId and successor generation.
For an inline all-BIGINT row, the record has the ordinary inline prefix and
one tagged little-endian signed value per schema ordinal. Generic records
carry the original boxed, nullable and overflow representations. The
page writer applies the same slot charge to both kinds.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Checked RowId and inline BIGINT schema | Check the exact record extent from the borrowed row width. If the record and slot do not fit, flush the pending page before claiming a fresh scratch range. | A checked disjoint range, or the existing flush failure. |
| Checked RowId and generic row | Encode with the existing schema, overflow references and budget checks before reserving its slot. Move the encoded record into the current page's private owners. | The original encoded bytes or the original first error. |
| Exact private record extent | Initialize the complete record in the admitted scratch range or borrow the stable generic allocation. Add its view to the ordered slots and charge its exact extent. | The same sequence of records and greedy page boundary. |
| Full page, next row would exceed its extent, or final flush | Validate and emit the same record page and record its original run witness. Clear the views before reclaiming their current owners and recycling the scratch. | The same canonical page, slot numbers and physical addresses. |
| Preparation or allocation fails | Discard the private plan with all of its views and record owners. | The current file and WAL retain their existing state. |

The numeric scratch capacity is one maximum inline record. All borrowed
scratch ranges are disjoint until the synchronous flush finishes. Their sum
fits that capacity because the page charge also covers its header and at
least one slot. Every generic view borrows the record allocation owned by
its vector. A move of the outer ownership list can move the vector owners
while the owned bytes stay at their retained address. The view owner stays
fixed for one table preparation. Scratch is overwritten only after the
views that borrow it are retired. Column-width and destination checks
precede every write of a borrowed numeric record. Its fully initialized
prefix includes the reserved zero bytes.

For `R` rows, `V` encoded bytes, `B` page bytes and `P` record pages,
the record stage takes `O(R + V + P * B)` time including page checksums and
padding. It uses `O(B)` page-local staging, in addition to the retained
after-images and directory/index state. Consecutive and fragmented sources
use the same cap. Native numeric records make no individual allocation.
The growable slot list is reused between pages. Generic allocations and
overflow processing keep their existing bounds. The refinement removes
the allocation failures associated with the replaced numeric owners.
Record extent admission remains before flushing the predecessor. Valid
numeric data is infallible in the admitted scratch range. Page extent,
RowId and I/O checks retain the logical or page failure order.

Check exact owning and borrowed record bytes for widths one, partial and
maximum, signed extrema and unaligned destinations. A rejected span keeps
its bytes intact. Compare complete native files with the prior writer
across full and partial pages, stable RowId gaps, the boxed overflow
control, and a page that shares a consolidated prefix with its packed
delta. Exercise a rejected page budget before publication. Compare native
Release latency and peak RSS for the packed workload and small controls.
