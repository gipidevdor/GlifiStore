# V3 typed row values [I]

- Authority [ADR 0030](../../adr/0030-v3-typed-pages.md) · [Physical row owners](../final-htap-integration.md#physical-row-and-column-owners)
- Requirement `GFS-FINAL-PAGED-HTAP-001`

## State and modes

`Q = {Input, Stream, Resolve, Values, Rejected}`, `Q0 = {Input}`. In encode mode
the writer borrows the admitted schema, typed values and physical references.
It emits the canonical typed stream and incorporates it into a row record.
The role is private until the caller publishes its row page, directory and
associated overflow pages through one transactional root. Failing an encode
step leaves the existing root and its values intact.
The staging planner can measure the exact stream extent from its borrowed
logical cells before assigning overflow addresses. This uses the same type,
width and budget checks as encoding and grants no page ownership.

In decode mode, the caller has checked the containing row reference and its
table, identity and version through the row-directory witness. The resolver
requires the root and exact overflow owner, including the row and column, and
retains the same snapshot. The admitted byte budget covers stream bytes and
materialized text bytes. Invalid placement, an incorrect reference or extent,
non-finite REAL, invalid BOOLEAN, an invalid length for the schema or a NULL
violation yields `corruption`. An invalid API descriptor yields
`invalid_argument`, an exhausted resource budget yields `limit`, and a reader
error propagates. Decode returns a complete owning row on success. Its private
buffers are released on error without transferring any cell.

## Canonical bytes

All integers use little endian. A row record begins with the four bytes
`GRC3`, followed by a mode byte and three role bytes. Modes 0 through 2
require those role bytes to be zero. In mode 0 the
remainder is the typed stream. In mode 1 the remainder is a 24-byte descriptor
holding the logical byte count (`u64`) and the overflow index reference
(`u64` ID and `u64` birth). A row record holds its stream inline when it fits
the row role limit, accounting for the eight-byte prefix. A larger stream uses
the row record's table and row as owner and `UINT32_MAX` as the column witness.
This witness is outside the column ordinal space. The stream may use its own
text descriptors. Each referenced page has positive identity and birth, a
physical ID distinct from the containing row and stream-index pages, and a
birth at most the birth of its containing witness.

Mode 2 admits a lossless fixed-width compact signed BIGINT row under the
[compact carrier model](v3-compact-bigint-rows.md) and
[ADR 0067](../../adr/0067-v3-compact-bigint-rows.md). Its payload is exactly
one signed 32-bit little-endian value per admitted nonnullable BIGINT
ordinal. The ordinary logical cell charge remains nine bytes.

Mode 3 uses a fixed signed 16-bit lane per column and at most one exact
64-bit exceptional value under the [narrow carrier model](v3-narrow-bigint-rows.md)
and [ADR 0074](../../adr/0074-v3-narrow-bigint-rows.md). Its role bytes
contain the checked one-based exceptional ordinal or zero and a final
reserved zero byte. It retains the same nine-byte logical cell charge.

The stream holds one cell per schema ordinal, in schema order. The tag is
`u8`. Tag 0 is NULL with no payload, tag 1 is signed BIGINT bits (`u64`), tag
2 is finite IEEE-754 binary64 bits (`u64`), tag 3 is inline TEXT (`u32` byte
count and exact bytes), tag 4 is BOOLEAN (`u8` equal to 0 or 1), and tag 5 is
overflow TEXT (`u64` byte count, `u64` ID, `u64` birth).
[ADR 0034](../../adr/0034-sql-temporal-decimal-types.md) defines tags 6, 7 and 8
for DATE, TIMESTAMP and DECIMAL. [ADR 0035](../../adr/0035-sql-time-and-interval-encodings.md)
defines tags 9 through 13 for fixed-width clock, zoned and interval values.
[ADR 0079](../../adr/0079-v3-contiguous-text-overflow.md) defines tag 14 for
an admitted contiguous run of overflow TEXT chunks with the same descriptor
width. Canonical inline text has at most 1,024 bytes. Longer text supplies a
checked overflow index or an admitted [contiguous chunk run](v3-contiguous-overflow.md)
with its zero-based column ordinal and exact logical byte count. The run is
restricted to an inline stream and a non-unary-primary-key TEXT column.
The text value limit is 1 MiB and the column may impose a tighter limit. The
stream admits at most 10,000 cells. Its worst case fits one overflow leaf's
capacity since each cell contributes at most 1,029 bytes.

For an external stream, validate its descriptor and the caller's byte budget
before deriving the largest encoding admitted by the schema. Each non-TEXT
column contributes its fixed tagged width. A TEXT column contributes the tag,
its four-byte length and its largest admissible inline value, capped at 1,024
bytes. If the column admits overflow, the 25-byte reference fits within that
column's inline maximum. NULL adds no larger alternative. Reject an extent
above the sum as `corruption` before allocating a stream buffer or invoking
the overflow reader. An extent within the bound still requires every checked
cell and exact stream consumption.

The schema-width bound adds `O(C)` time over the admitted column count `C`
and constant auxiliary space. The format-wide bound on each contribution
also bounds the sum, so it fits the stream extent type. The check performs no
additional reads and does not apply to ordinary inline row decoding. A byte
budget rejection keeps its existing priority over the schema-width check.

## Invariants and refinement

The borrowed inline TEXT strategy binds a checked schema once. It admits
one through eight nonnullable TEXT ordinals and otherwise nonnullable
BIGINT columns. A bound shape owns the ordered TEXT ordinals, inline
length limits and byte extents of the intervening fixed BIGINT spans.
A shape whose minimum encoding exceeds the inline extent declines.
The reader borrows the same checked record witness as ordinary decode.
It accepts only the inline carrier with the exact prefix, every fixed
span and tag, every TEXT tag, declared length limit and exact end.
Record stream bytes plus **all** reached TEXT extent lengths must fit the
ordinary decoder budget, including TEXT fields outside the selected
predicate lane. On success it lends only the selected ordinal's TEXT
bytes within the record's lifetime and reports the charged catalog extent.
Every BIGINT bit pattern is a value and needs no unboxing for this strategy.
Inline TEXT has the same tag, length and bytes in both extent calculations.
Embedded zeros and other uninterpreted bytes remain in the binary value;
UTF-8 validation belongs to the reached SQL predicate, not the record codec.

A declined shape, carrier or validation returns no view and permits ordinary
owning decode on the same record as the only source of a diagnostic. In
particular, a malformed field, overflow value and tightened byte budget
follow ordinary precedence and resolution. A checked record requires
O(C) tag work over C columns, independent of the number of skipped BIGINT
payload bytes. The view and bound shape take constant auxiliary space,
bounded by eight TEXT fields irrespective of schema width.
The failed check plus fallback stays linear in C and the visited payload
bytes. Admission and the borrowed attempt add no page requests.

The binding preserves NULL, signed BIGINT, BOOLEAN, exact finite REAL bits
including signed zero, uninterpreted TEXT bytes, checked date, time and interval
coordinates and exact declared-scale decimal values. Row admission enforces
the bound precision and interval qualifiers. [ADR 0036](../../adr/0036-temporal-column-modifiers.md)

The carrier choice and trailing length are canonical. Decode checks a descriptor before reading any
target bytes. Scalar checks and overflow witnesses bind a typed value to the
checked schema and row owner. The resolver must check the index, ordinal and
every chunk it reads. Publication must additionally verify the reachability,
ownership and retirement of the complete row and its distinct page graph.

The [native checks](../../../tests/paged_row_values_tests.cpp) witness canonical
bytes, finite domains and constraints, mixed inline and overflow records,
exact schema stream bounds, budget precedence and error propagation without
partial output. The
[native writer fixture](../../../tests/paged_catalog_writer_values_tests.cpp)
reads the values from the committed and reopened root.
