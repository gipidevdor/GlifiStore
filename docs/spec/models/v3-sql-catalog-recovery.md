# V3 SQL catalog recovery

- Status [I] implemented and locally verified on macOS arm64.
- Requirement GFS-STORAGE-001.
- Evidence [native public SQL cutover](../../../engineering/evidence/native-v3-sql-cutover-local-2026-12-11/README.md).
- Authority [V3-only cutover](../../adr/0048-v3-sql-cutover.md) and
  [V3 catalog graph](v3-catalog-reader.md).
- Composition [durable paged SQL reads](v3-durable-sql-snapshots.md) and
  [public SQL publication](v3-public-sql-publication.md).

## States and authority

The opened V3 file owns the selected anchor. This adapter reconstructs the
resident SQL representation for selected source tables or for a complete
write view. The caller serializes access and retains the file and
requested root until recovery finishes. The adapter starts with an empty
private catalog. Read ordering follows the checked catalog graph,
then the increasing live RowIds of each table. The adapter borrows the
active schema during a table visit and owns every reconstructed catalog
object.

| Source and guard | Action | Outcome |
| --- | --- | --- |
| Empty private owner, checked file anchor | Capture its generation and choose recovery budgets. | Catalog traversal. |
| Catalog, checked table and schema | Allocate one private schema/row owner. Admit the recorded consolidated prefix and retain the descriptor's table revision. | Row assembly. |
| Rows, checked live row within row, cell and byte budgets | Bind its logical identity and move decoded cells to the prefix's column owner or the packed/boxed delta. | Advance one live ordinal. |
| Rows, all locators checked | Check the exact consolidated count and RowId high water. Verify each physical unary key by comparing it to the typed row at its retained RowId. | Table settled. |
| All tables settled and anchor unchanged | Validate catalog-wide SQL invariants, including composite key uniqueness, and measure its retained logical extent. | Return the one private catalog. |
| Any first failure | Propagate the precise codec, I/O, bound or SQL diagnostic and drop all temporary and private owners. | No catalog escapes. |

The consolidated count counts live rows, independent of tombstones and
physical offsets. It assigns an exact leading interval of the checked SQL
sequence to the immutable column owner. It must not exceed the number of
live rows. A ROW table cannot have a consolidated prefix. Reached
[BIGINT segment](v3-durable-column-segments.md) locations resolve through
their own checked manifest, witness and column pages. A newer row
record can replace one segment position through the same directory.
A declared unary key must have a physical index whenever the table has
live rows. Each index entry names the row that owns its exact typed key.
Sorted distinct keys make this relation injective. Matching entry and live
row counts make it surjective. A declared composite key has no physical
index in this profile. Its existing checked relational comparator verifies
uniqueness before the catalog enters the engine. NULL and value semantics
remain those of the schema-checked typed row codec.

Traversal retains one V3 page path per active tree and one typed row
at a time, independently of total persistent rows. Recovery retains an owning
catalog and materializes each live cell once. Logical row, cell and byte
admission precedes insertion. An index leaf makes no extra directory
reads. Dense row identities can resolve in constant time, and sparse
identities use binary search. The source schema, row, file and traversal
budgets remain checked. Full resident recovery costs at least one read of
reachable durable values and index witnesses. A retained cold epoch and
the lower-level file admission have separate read boundaries. If recovery
rejects, it releases the private owner and leaves the cold view available.
If it succeeds, the public file owner checks the generation and publishes
the reconstructed catalog for that same epoch. Only the V3 file recovery
protocol can change durable bytes during file admission.
The [private record read](v3-private-record-read.md) checks each recalled
row page's envelope once on the same bytes used for typed validation.
It preserves the read budget and first failure of the copying route.

### Inline BIGINT index witnesses

The ordinary index node opener checks the complete node before any slot
can affect recovery, including its qualified owner, role, count, geometry,
key type and strict order. Non-TEXT bindings cannot have external key
slots. For those bindings, the separate overflow traversal may return after
checking the same inherited height and fences. TEXT retains its ordered
overflow checks and diagnostics.

For a checked BIGINT leaf, each key extent is exactly eight bytes and
every signed bit pattern is admitted. Recover the exact little-endian
signed key and compare it to its immutable typed row through the same
RowId-to-ordinal witness. Direct signed equality has the same accepted
pairs and mismatch diagnostic as encoding and comparing the typed
probes. Check the stored RowId before reading the resident key and
record a rank only after equality. The admitted leaf count, complete tree
order and exact cardinality retain the original one-to-one proof. Each
successful prefix records exactly the same encounter ranks. Other key
types preserve their existing decoder and comparator.

Check signed extrema, wrong RowId, wrong typed key, reordered RowIds,
retained rank order, mixed column layouts and the TEXT overflow control.
Exercise an extra-entry error before leaf contents can affect recovery,
and verify a later bad leaf leaves the recovering owner private.

## Refinement obligations

Verify empty/opened catalogs, exact typed/text/nullable cell values, sparse row
identities after deletion, column prefix and delta reassembly, logical
row encounter order, key/cardinality/identity corruption, composite
duplicates and caller resource boundaries. Compare cold SQL results with
the verified resident view of the same generation. Exercise a failed
resident transition after a successful paged read, as well as consolidation
and retention across a later generation.
[Native graph and SQL recovery fixtures](../../../tests/paged_catalog_reader_tests.cpp)
cover the typed assembly and first-error outcomes.
