# V3 table descriptors [I]

- Requirement `GFS-FINAL-PAGED-HTAP-001`
- Authority [ADR 0030](../../adr/0030-v3-typed-pages-and-offline-publication.md) · [Storage v3](../storage-v3.md) · [Table and row identity](../final-htap-integration.md#row-identity-and-indexes)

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

The catalog envelope holds a body of exactly 104 bytes. All integer fields
use explicit little-endian order.

| Body offset | Bytes | Field |
| ---: | ---: | --- |
| 0 | 4 | ASCII `GVT3` |
| 4 | 2 | Format version `1` |
| 6 | 1 | Requested layout, `1` ROW, `2` COLUMN, `3` HYBRID |
| 7 | 1 | Reserved zero |
| 8 | 8 | Positive stable `TableId` |
| 16 | 8 | Positive schema version |
| 24 | 8 | Positive generation of latest logical table change |
| 32 | 8 | Highest `RowId` issued, zero before the first issuance |
| 40 | 16 | Nonnull schema root with catalog page kind |
| 56 | 16 | Optional root with row-directory page kind |
| 72 | 16 | Optional primary-key root with index page kind |
| 88 | 16 | Optional root with segment-manifest page kind |

Each `PageRef` has a page ID (`u64`) followed by its birth (`u64`). A null
optional descriptor is exactly `(0,0)`. An admitted child reference has a
positive representable ID and a positive birth no later than its parent. The
physical IDs of all nonnull children and the containing page are distinct.
The logical table revision is no later than the page birth. The schema
version is compared to the version bound by the schema stream. The primary
index and segment manifest require a row directory. Before the first issued
RowId all three optional references are null. Later tombstone reclamation
can leave all three null while the high-water value stays positive.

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
