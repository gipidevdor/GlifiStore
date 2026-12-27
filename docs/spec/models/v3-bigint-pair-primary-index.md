# V3 two-BIGINT primary index [I]

- Requirement `GFS-FINAL-PAGED-HTAP-001`
- Authority [ADR 0095](../../adr/0095-v3-bigint-pair-primary-index.md) · [Primary index](v3_primary_index.md) · [Storage V3](../storage-v3.md)
- Implementation [Wire and lookup](../../../src/storage/paged/primary_index.cpp) · [Catalog writer](../../../src/catalog/paged_catalog_writer.cpp) · [Catalog reader](../../../src/catalog/paged_catalog_reader.cpp)

A composite primary key is the ordered tuple of the declared member coordinates.
The admitted physical representation covers exactly two nonnullable BIGINT members
in schema order, including a table with other payload types. The logical comparison
is lexicographic signed order, with equality precisely when both coordinates agree.
Every member is nonnull. Existing compound-key validation remains the constraint
authority for writes. Other compound domains retain their ordinary checked route.

## States and transitions

An admitted schema with no rows has a null index. A legacy compound schema with
live rows can also have a null index. A complete logical table replacement obtains
a checked encounter or sorted key order, emits pages privately, and publishes
its qualified root together with the row directory. An ordered row-backed
DELETE can preserve survivor records and rebuild the surviving tuple tree
after a checked predecessor census. A pure layout change can retain the
index because key and row identity are invariant. Reject an invalid
shape, order, duplicate, row identity, page bound or failed write before
publication. The previous generation remains independently usable by a snapshot.

Mode 3 primary index nodes have the existing 24-byte header and slot directory.
The type tag is 13, version is 3 and the final header field is the degree 2.
The concatenation of two signed 64-bit little-endian bit patterns has extent 16.
Each admitted leaf contains strictly increasing keys and nonzero row identities.
Each branch contains at least two strictly increasing minimum fences and qualified
child links. Its height decreases by one along every edge. External slots are
excluded. The actual table schema and schema version bind each ordered member.
Modes 1 and 2 retain their existing wire interpretation. An older reader rejects
the new mode. There is no separate catalog, transactional authority or file format.

## Refinement obligations

A full catalog scan validates each live row against the index's matching RowId,
checks all index fences, and compares leaf cardinality to live cardinality.
Recovery additionally resolves each index entry against the recovered typed row.
The reachability census follows every child root through the ordinary checked
index parser. A mode change, incorrect schema, malformed byte extent, duplicate,
misrouted row, invalid child, or excess index entry causes rejection. Legacy
compound keys with no root still undergo ordinary uniqueness verification.

The indexed SQL route admits only exact nonfallible equality of both key members
and simple column projection under the same high-water work guard as unary point
selection. Binding occurs before lookup. A hit resolves the live row and verifies
both typed coordinates. A first miss traverses the authoritative row directory through the checked
record decoder, under the same row, cell, byte and read budgets. A matching
native [pair gap witness](v3-pair-index-refinement.md) can reuse an earlier
complete directory observation after the index probe.
Unsupported predicates, projections, and parameter shapes use ordinary selection.
Source rows and index pages retain their generation owner through every read.

## Bounds

For N rows and fixed degree two, the checked key order needs O(N) work for
monotone input and O(N log N) comparisons for unordered input, with bounded
private paged ordering storage. One leaf buffer plus one level of fences is
O(N / F + F) auxiliary entries, where F is bounded by the fixed page fanout
(582 leaf and 452 branch entries). Resident source
construction can retain O(N) compact pair coordinates. The emitted tree is O(N / F)
pages, with logarithmic path height bounded by the existing index height ceiling.
Lookup validation reads O(log_F N) index pages plus the row-directory and record
path. An unproved absence can require O(N) rows and their pages. The ordinary
catalog census and recovery remain linear in the reached data plus the cost of
per-row index probes. Repeated reads may share a checked node only within its
immutable owner. The page, row, cell, SQL work and byte ceilings apply throughout.

## Native witnesses

[Codec tests](../../../tests/paged_primary_index_tests.cpp) use independent
wire bytes, signed extreme keys and a resealed malformed node and fence.
[Reader tests](../../../tests/paged_catalog_reader_tests.cpp) check missing,
extra and wrong-row entries through a cursor, callback census, native census
and recovery. [Writer tests](../../../tests/paged_catalog_writer_tests.cpp)
exercise arbitrary tuple order, a branch boundary, duplicate rollback,
snapshot retention, logical mutation, consolidation, reclamation and reopen.
[Pair path-copy mutation and retained miss witnesses](v3-pair-index-refinement.md)
extend the bounded primitive to single selected row-backed erasure. General tuple
domains, secondary-index DDL, prefix/range probes and key-changing pair updates
remain open.
