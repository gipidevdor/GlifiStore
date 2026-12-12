# Exact logical accounting of a paged catalog

- Status **[I]** for the measured accounting profile
- Requirements `GFS-FINAL-PAGED-HTAP-001`, `GFS-REFERENCE-WIDE-001` and `GFS-TX-001`
- Composition [catalog validation](catalog-count-validation.md),
  [extent ownership](catalog-size-reuse.md) and [V3 publication](v3-public-sql-publication.md)

## Authority and state

A successful measurement observes one checked file owner and its exact
anchor under the caller's existing serialization. It retains catalog,
table, live-row and logical-byte counters. The result contains table IDs,
live row counts and cumulative logical cells and bytes in catalog order.
It acquires no allocation claim. A caller can reuse a measurement only
for the same file owner and anchor. Transfer to a newly published anchor
requires a reviewed exact logical delta. Table lookups bind their cursor
and descriptor ID to that anchor before using a retained table count.

The canonical charge is the resident catalog envelope plus, for each
table, its canonical name, schema, storage and row-count fields and its
typed live-cell charges. Physical page headers, birth stamps, RowIds,
tombstones, index bytes and overflow framing contribute no logical bytes.
Both row records and a consolidated prefix charge a cell through the
same typed codec. The two fixed row-count fields are present for every
table, including empty tables or a table with one physical placement.

## Guarded transitions and outcomes

| State and event | Guard and action | Successor and outcome |
| --- | --- | --- |
| Ready, measure | Admit the exact file and root through the existing scanner. | Begin a private count, with no mutable catalog or publication. |
| Visit checked table | Charge its canonical metadata. Admit the known prefix and dimensions against the catalog limits. | Retain a width and counters for the current table. |
| Visit checked live row | Charge its exact typed cells once in stable row order. Update checked table rows and global cells. | More private counts. Tombstones add no live cells. |
| Complete native index check | Use the scanner's checked unary lookup and cardinality evidence. Compare prior and current compound tuples with the resident typed comparator. | A strict prefix proves uniqueness. Equality rejects. An inversion requests ordinary recovery. |
| Verify final anchor and extent | Require the same anchor and all checked dimensions and byte limits. | A reusable exact extent witness. |

Measurement does not authorize a new INSERT. The writer separately
validates incoming values, uniqueness, logical count growth and physical
WAL limits and then checks its publication authority. A caller using
measurement as an optional shortcut retains ordinary recovery for shapes
or failures requiring the resident diagnostic authority.

## Bounds and witnesses

Memory is bounded by the existing scanner's checked trees, one decoded
row or tile, one preceding compound tuple and metadata for at most 128
tables. The scan charges each logical cell and admits at most 16,777,216
checked page reads. Existing unary checks can
probe an index once per live key and check its full leaf cardinality.
Exact byte, cell and row totals must match resident validation for row,
consolidated and mixed table layouts. Cover an empty file, absence, live
NULL slots, typed TEXT and DECIMAL charges, row deletion and changed
generations. Checked malformed data must never supply an extent witness.
