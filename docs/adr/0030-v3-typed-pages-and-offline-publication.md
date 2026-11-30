# ADR 0030 — Define bounded v3 page roles and offline publication

- Status accepted refinement of [ADR 0024](0024-final-paged-htap.md)
- Requirements GFS-FINAL-PAGED-HTAP-001, GFS-V3-FILE-FOUNDATION-001 and GFS-V3-CUTOVER-PREP-001

## Decision

Use the existing checked v3 envelope for row data, row directories, table
descriptors, catalog name nodes, schema chunks, primary index nodes, allocation
leaves and overflow values. The component models define the exact payload
bytes and the admitted profiles. Identity, birth generation and explicit
bounds travel with every physical reference. The typed row stream preserves
scalar bits and binds each overflow value to its table, row and column.
Primary index comparator version 1 admits homogeneous typed keys within its
declared inline byte limit. Catalog name nodes likewise admit a bounded inline
name. [ADR 0031](0031-verify-and-install-v3-import.md) uses full overflow
comparison for both roles during typed conversion. Private allocation
plans borrow the checked base ledger and have no durable authority on their own.
The append-only file profile keeps its existing successful commit and replay
contract while durable reuse is prepared.

An offline import owns the v2 source locks while recovering a private copy and
validating the logical contents of a separately staged v3 image. Publish an
independently verified v3 main by one native no-replace installation with a
parent synchronization. This transition requires a reserved destination
namespace with an absent sidecar and a private staging subdirectory. Directory
separation prevents staging cleanup from aliasing a published filename.
The staging writer retires its redo before installation. The published
file binds its ordinary sidecar at open. Post-install sync failure is
indeterminate.

The live cutover remains one admission change after the complete v3 catalog,
indexed SQL mutations, overflow ownership, durable reuse and migration
witnesses meet the [integration contract](../spec/final-htap-integration.md).
The internal components prepare that boundary. The v3 WAL acknowledgement
sequence and legacy catalog interpretation keep their existing contracts.

## Model authority

- [Allocation leaves](../spec/models/v3-allocation-leaves.md)
- [Typed row pages](../spec/models/v3-row-pages.md)
- [Typed row values](../spec/models/v3-row-values.md)
- [Table descriptors](../spec/models/v3-table-descriptor.md)
- [Catalog name tree](../spec/models/v3-catalog-name-tree.md)
- [Schema streams](../spec/models/v3-schema-stream.md)
- [Primary indexes](../spec/models/v3_primary_index.md)
- [Overflow values](../spec/models/v3-overflow-leaf.md)
- [Legacy import source](../spec/models/v2-import-source.md)
- [Atomic import publication](../spec/models/v3-import-publication.md)
