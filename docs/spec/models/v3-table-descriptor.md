# V3 table descriptors [I]

- Requirement `GFS-FINAL-PAGED-HTAP-001`
- Authority [ADR 0030](../../adr/0030-v3-typed-pages.md) · [Storage v3](../storage-v3.md) · [Table and row identity](../final-htap-integration.md#row-identity-and-indexes)

## State and modes

`Q = {Input, Envelope, Body, Admitted, Rejected}`. In encode mode, checked
metadata produces a private owning page image. Decode first checks the v3
envelope, including the expected database identity, physical incarnation and
catalog role. It then checks a fixed-length table descriptor body and the
expected stable `TableId`. An admitted descriptor owns its scalar values and
physical references. It carries the table's requested storage layout.
Physical placement follows the separately checked row and segment owners.

The schema root is required. It points to the catalog role for the table's
schema stream. Binding the table name and reconstructing its column names and
types from that stream is a separate checked traversal. Schema length and
identifier length follow the SQL and schema stream contracts. A descriptor
has constant width regardless of schema size.

## Exact body bytes

The catalog envelope holds the 104-byte body for a table with no consolidated
prefix. A positive consolidated prefix uses the 112-byte extension when
logical and physical revisions coincide. Version 3 uses a 120-byte body
with a positive older logical revision after a pure placement publication.
All integer fields use explicit little-endian order.

| Body offset | Bytes | Field |
| ---: | ---: | --- |
| 0 | 4 | ASCII `GVT3` |
| 4 | 2 | Format version `1`, `2` or `3` for the 104-, 112- or 120-byte body |
| 6 | 1 | Requested layout, `1` ROW, `2` COLUMN, `3` HYBRID |
| 7 | 1 | Reserved zero |
| 8 | 8 | Positive stable `TableId` |
| 16 | 8 | Positive schema version |
| 24 | 8 | Positive physical table revision, including pure placement |
| 32 | 8 | Highest `RowId` issued, zero before the first issuance |
| 40 | 16 | Nonnull schema root with catalog page kind |
| 56 | 16 | Optional root with row-directory page kind |
| 72 | 16 | Optional primary-key root with index page kind |
| 88 | 16 | Optional root with segment-manifest page kind |
| 104 | 8 | Positive consolidated prefix, present only in the extended body |
| 112 | 8 | Positive logical table revision, strictly below physical revision, present only in version 3 |

Each `PageRef` has a page ID (`u64`) followed by its birth (`u64`). A null
optional descriptor is exactly `(0,0)`. An admitted child reference has a
positive representable ID and a positive birth no later than its parent. The
physical IDs of all nonnull children and the containing page are distinct.
The physical table revision is no later than the page birth. Versions 1
and 2 imply logical revision equality. Version 3 preserves the previous
logical revision after checked pure consolidation. See
[logical table revisions](v3-logical-table-revisions.md).
The schema
version is compared to the version bound by the schema stream. The primary
index and segment manifest require a row directory. Before the first issued
RowId all three optional references are null. Later tombstone reclamation
can leave all three null while the high-water value stays positive.
A positive prefix belongs to a column or hybrid table with a row directory.
The count cannot exceed the RowId high water. The catalog scan checks it
against the actual live row count. The first rows in RowId order restore
the SQL column segment. See [V3 SQL catalog publication](v3-sql-catalog-publication.md).

## Transitions and outcomes

Invalid encode inputs, including aliases, malformed child pairs or revision
and layout values outside the admitted domain, return `invalid_argument`.
Invalid expected identity, incarnation or table input to decode also returns
`invalid_argument`. Envelope errors, unexpected owner, body size, reserved
bytes, unsupported layout tags and invalid stored references return
`corruption`. A traversal uses each typed child reference through the same
admitted snapshot. This codec checks local metadata and issues no file I/O.

A positive RowId issuance request privately returns the inclusive interval
from prior high-water plus one to prior high-water plus requested count.
Zero count returns `invalid_argument`. If the interval exceeds `u64`, return
`limit` before changing anything. Accepting a plan is the writer's
responsibility. A prepared writer must validate its current table revision
and high-water state, then publish the new counter with the logical rows in
the same commit. Failed or discarded plans have no durable authority. An
update, delete, move or consolidation preserves each row identity and uses
the previous high-water if it issues no identities.

## Refinement obligations

The [native checks](../../../tests/paged_table_descriptor_tests.cpp) compare
independent exact bytes for each layout, check optional link shapes and typed
roles, and exercise malformed checksummed bodies, mismatched expectations,
and issuance exhaustion. End-to-end verification must additionally bind the
catalog's name lookup to one descriptor, validate the schema stream and
verify logical visibility and the counter transition through commit and
recovery.
