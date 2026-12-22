# V3 compact lossless signed BIGINT row carrier

This refinement of [typed row values](v3-row-values.md), [packed row pages](v3-row-pages.md)
and [private commit staging](v3-private-commit-staging.md) reduces the
physical record extent of an admitted row with at least three nonnullable
BIGINT columns within the existing inline BIGINT width. Every value must
be in the closed interval `[INT32_MIN, INT32_MAX]`. The logical value,
catalog byte charge, RowId, record version, order and visibility are the
same as those of the ordinary tagged stream.

| State and guard | Action | Outcome |
| --- | --- | --- |
| A private typed row has checked schema and values | Attempt a compact record in a bounded detached scratch. Require the exact inline width and encode each signed value with its 32-bit little-endian bits. | A fully prepared compact record, or decline on the first value outside the signed 32-bit interval. Decline does not alter page preparation or SQL state. |
| Compact record admitted | Use its exact physical bytes for the ordinary per-slot page charge and original append sequence. | One canonical mode-2 row slot, with the same logical row and all ordinary outer page checks. |
| Compact shape or value declined | Emit the ordinary tagged stream through the existing checked private encoder. | One mode-0 record, with its normal extent and first error. |
| Checked row record acquired | Check GRC3 prefix, mode and reserved bytes. For mode 2 require the admitted nonnullable BIGINT schema, exact physical extent and logical byte allowance of nine bytes per column before decoding all signed lanes. | Complete owning row or checked dense projection. All 32-bit patterns denote valid signed values. No overflow page requests are needed. |
| Exact mutation witness has a tagged expected record | Match schema width, complete mode-0 tags and the signed values of the checked compact record. Keep the existing mismatch diagnostic before materializing the row. | The same typed row/key and version witness, or the ordinary mismatch rejection. Other carriers retain the exact byte comparison. |
| Page, allocation, logical limit or transfer failure | Discard private input or follow the ordinary armed commit outcome. | No partial row or extra publication authority. |

The fixed record prefix is `GRC3`, byte 4 equal to 2, bytes 5–7 zero.
The payload is exactly `4C` bytes for `C` columns. The bit representation
is the canonical little-endian `uint32_t` of a checked signed 32-bit
value. Decode bit-casts to `int32_t` and widens to `int64_t`. Neither
the compiler's object representation nor host byte order is persisted.
The minimum admitted width of three bounds the additional scratch and
avoids a new carrier for narrow scalar rows where fewer persisted pages
are unlikely. Maximum width remains the ordinary inline width, including
the logical stream limit. Nullability or another scalar type declines the
writer route and rejects a compact carrier in such a schema.
The compact owning decoder first qualifies the mode, physical extent and
schema, then checks its logical byte budget. The ordinary modes retain
their existing diagnostic order. Cross-mode mutation equality requires
the exact nonnullable BIGINT schema before qualifying the signed cells.

The native span encoder can use two independent checked signed lanes at
a time, and the decoder can widen complete groups of four lanes. Its
Darwin ARM64 specialization verifies narrowed values by widening and
comparing the original lanes, and writes or reads only the admitted
little-endian bytes. The scalar tail and reference path perform the same
signed conversion and exact extent checks. A checked borrowed tagged
stream can supply values to the same detached preparation without any
new allocation. No unchecked compact byte is used as a canonical private
tagged stream. A dense cursor may decode compact rows into its existing
native scratch; generic and mixed-layout paths use the same schema check.

For `C` columns, a compact attempt costs O(C) time and at most one bounded
record extent of private scratch. A rejected attempt followed by the
tagged encoder remains O(C). Successful output reduces each record from
`8+9C` to `8+4C` bytes, before the existing 20-byte slot charge. For `R`
uniform compact rows, page count is `ceil(R / floor((B-H)/(28+4C)))`,
where B is the page payload and H its existing row-page prefix. Mixed
shapes use the checked sequential packer and retain the ordinary worst
case. The directory, index and logical caps remain checked independently.
An early minimum-frame admission uses the smallest admitted record extent,
and each actual frame is still admitted before preparation. Optional
reservation may use the ordinary upper estimate. No tighter logical byte
allowance follows from the compression. Every logical WAL frame remains a full
checked page image and the existing replay order and durability barriers
are retained. Existing mode-0 and mode-1 records and all other page roles
remain valid. A reader without mode-2 support rejects the reached carrier.

Verify exact signed boundary values, mixed widths and a declined full-range
row, malformed length and mode/reserved bytes, nonnullable schema binding,
zero and exact logical byte limits, checked projections, close/reopen and
mutation (including a compact old witness and an ordinary new row),
compaction and consolidation, retained epochs and recovery. Exercise
unaligned wire spans and scalar tails. Compare native Release latency,
write traffic, file extent and peak RSS with the actual prior source on
small, mixed and million-row shapes before qualifying default use.
