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

Private transaction admission measures the retained root and checks compound
keys in table order after the catalog traversal. During that traversal each
compound table may prove a strict key sequence using the same ordered tuple
comparison. Equality or inversion clears its proof and comparison stops for
that table. All row, page, index and extent checks still complete in the
original order. A successful strict proof covers the empty sequence, a
singleton and every increasing sequence at that anchor.

After extent admission, a table without this proof is read again under the
same epoch. Validate each whole row and stage its key components in declared
constraint order, retaining the original RowIds and checked count. The
ordinary typed uniqueness test reads that projected spool. It compares the
same tuples and reports duplicate persisted keys with the same diagnostic.
Read, geometry and quota checks from the first traversal continue to precede
the deferred compound diagnostic. No proof crosses a table or epoch.

Native measurement can retain checked inline primary-index frames and prove
complete ordered index closure using the [native census model](v3-catalog-census-reuse.md).
The same logical page-read charges and ordinary first reached failure govern
its complete and declined paths.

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
The strict compound prefix adds at most one tuple comparison per reached row
and no independent I/O. For `R` rows with `B` decoded bytes and `K` encoded key
bytes, a deferred table adds `O(R + B)` checked decoding and `O(R + K)` private
staging transfer before the existing bounded key sort. Only key bytes and
frame metadata contribute to that scratch extent. Key comparisons include
the compared TEXT prefixes, and the keyed sort retains its existing run and
page bounds. The projected path preserves nullable and overflow payloads in
the source without copying them into its private key spool.
Exact byte, cell and row totals must match resident validation for row,
consolidated and mixed table layouts. Cover an empty file, absence, live
NULL slots, typed TEXT and DECIMAL charges, row deletion and changed
generations. Check reversed key ordinals, nonadjacent duplicates after an
inversion and a later malformed row competing with an earlier equal key
pair. Checked malformed data must never supply an extent witness.
