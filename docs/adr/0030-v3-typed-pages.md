# ADR 0030 — Define bounded V3 page roles

- Status accepted refinement of [ADR 0024](0024-final-paged-htap.md)
- Requirements GFS-FINAL-PAGED-HTAP-001, GFS-V3-FILE-FOUNDATION-001 and GFS-V3-CUTOVER-PREP-001

## Decision

Use the existing checked v3 envelope for row data, row directories, table
descriptors, catalog name nodes, schema chunks, primary index nodes, allocation
leaves and overflow values. The component models define the exact payload
bytes and the admitted profiles. Identity, birth generation and explicit
bounds travel with every physical reference. The typed row stream preserves
scalar bits and binds each overflow value to its table, row and column.
Primary index comparator version 1 admits homogeneous typed keys.
The checked key and name models define inline bounds and overflow admission.
Private allocation plans borrow the checked base ledger and have no durable
authority on their own. The append-only file profile keeps its successful
commit and replay contract while durable reuse is prepared.

The [public SQL path](../spec/models/v3-public-sql-publication.md) publishes
typed pages through one V3 pager under [ADR 0048](0048-v3-sql-cutover.md).

## Model authority

- [Allocation leaves](../spec/models/v3-allocation-leaves.md)
- [Typed row pages](../spec/models/v3-row-pages.md)
- [Typed row values](../spec/models/v3-row-values.md)
- [Table descriptors](../spec/models/v3-table-descriptor.md)
- [Catalog name tree](../spec/models/v3-catalog-name-tree.md)
- [Schema streams](../spec/models/v3-schema-stream.md)
- [Primary indexes](../spec/models/v3_primary_index.md)
- [Overflow values](../spec/models/v3-overflow-leaf.md)
