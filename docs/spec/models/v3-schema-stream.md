# V3 schema stream [I]

- Requirement `GFS-FINAL-PAGED-HTAP-001`
- Authority [ADR 0030](../../adr/0030-v3-typed-pages.md) · [ADR 0048](../../adr/0048-v3-sql-cutover.md) · [Storage v3](../storage-v3.md) · [Table descriptor](v3-table-descriptor.md)

## State and modes

`Q = {Input, Definition, Image, Head, Reading, Checked, Visible, Rejected}`.
The definition encoder borrows a table name, positional `Column` definitions
and optional ordered composite key ordinals. It checks shape, keys and a byte
budget and returns exact owning stream bytes.
A separately planned writer slices these immutable bytes into full chunks and a
possibly short final chunk, then assigns each chunk one typed catalog page and
the required incarnation references. The codec returns private owned images.
The writer publishes the schema root with the table descriptor in its commit.

The schema reader borrows one snapshot-admitted page callback. It checks the
head's owner, role, identity, incarnation, extent and zero origin before checking
the byte budget. As it consumes typed metadata it reads exactly the referenced
successors and reuses one scratch page. A partial field or name can cross a page
boundary. Names copy into pending owning metadata. Output becomes visible
after the complete definition and all required page links pass their guards.
Reader failure propagates that error with no partially decoded schema result.

Encode and read bounds cover the number of columns and each name, the declared
definition-byte budget and the temporary uniqueness set for at most 10,000
columns. A fixed-size membership bitmap checks tuple ordinals. The reader
retains at most one scratch chunk, the decoded definition and the admitted
ordinal count. Its byte budget charges every stream byte. C++ column objects
and the bounded name set add metadata overhead. The allocator failure outcome
is `limit`.
Incorrect expected identities and invalid encode input return `invalid_argument`.
An invalid body, owner/ordinal mismatch or malformed typed stream returns
`corruption`. An admitted definition or page image beyond the allowed extent
returns `limit` during encoding and budget admission.

## Catalog chunk body

Each chunk uses the `catalog` role and a 56-byte body prefix. The remaining
role capacity is `16384 - 64 - 56` bytes. All integer fields use explicit
little-endian encoding.

| Body offset | Bytes | Field |
| ---: | ---: | --- |
| 0 | 4 | ASCII `GVS3` |
| 4 | 2 | Format version `1` |
| 6 | 2 | Reserved zero |
| 8 | 8 | Positive table ID |
| 16 | 8 | Positive schema version |
| 24 | 8 | Exact total stream bytes |
| 32 | 8 | Byte offset of the chunk |
| 40 | 16 | Next catalog `PageRef`, exactly `(0,0)` at the end |
| 56 | Variable | Stream bytes for this chunk |

The offset is a multiple of capacity and strictly within the stream. Each
chunk has the lesser of capacity and the remaining byte extent. A nonfinal
chunk has a positive, representable successor with a distinct physical ID
and birth no later than its parent. The successor has the same owner and
total, and its offset equals the end of the current data. This strictly
increasing offset bounds traversal and rejects cycles, gaps and overlapping
positions within the admitted stream. The callback validates each referenced
incarnation in the pinned snapshot before making bytes available to the decoder.

## Logical schema bytes

The stream begins with a name length (`u32`) and a column-count field (`u32`),
followed by exactly the table name bytes. Bit 31 of the column-count field
selects the composite key trailer. Bits 0 through 30 hold the positive column
count, at most 10,000. Names have positive length at most 1 MiB and preserve
every byte. Column definitions follow in SQL ordinal order. Each has a 12-byte
prefix followed by its name.

| Column offset | Bytes | Field |
| ---: | ---: | --- |
| 0 | 4 | Column name byte length |
| 4 | 4 | Checked column attribute from [ADR 0034](../../adr/0034-sql-temporal-decimal-types.md) and [ADR 0036](../../adr/0036-temporal-column-modifiers.md) |
| 8 | 1 | Type tag, `1` BIGINT, `2` DOUBLE, `3` TEXT, `4` BOOLEAN, `5` DATE, `6` TIMESTAMP, `7` DECIMAL, `8`–`12` clock, zoned and interval types from [ADR 0035](../../adr/0035-sql-time-and-interval-encodings.md) |
| 9 | 1 | Flags, bit 0 nullable and bit 1 primary key |
| 10 | 2 | Reserved zero |
| 12 | Variable | Exact column name bytes |

Other type tags and flag bits reject. TEXT uses the attribute for its byte
limit and DECIMAL packs precision and scale in its low two bytes. Time,
timestamp and interval attributes check declared precision and qualifiers.
BIGINT, DOUBLE, BOOLEAN and DATE require zero. Column names are distinct
by byte equality. A unary primary key is unique in the schema and cannot be
nullable. Without the composite flag, the definition ends after the last column
and keeps its prior canonical bytes.

A flagged stream ends with a `u16` member count followed by exactly that many
`u16` column ordinals in declared key order. The count is at least two and at
most the schema width. Every ordinal is distinct, in range and nonnullable.
The flag claims the primary-key slot while validating columns, so a unary key
flag rejects at its column. Admit the exact remaining trailer size before
allocating its ordinal vector. Check each ordinal before reading the next one.
Any part of the trailer may cross a chunk boundary under the same checked
stream protocol. Earlier readers reject the new column-count bit.

The logical catalog binds the exact table name and stable `TableId` to the
schema root and version. The ordered tuple describes a schema constraint.
A reader or planner that requires a physical index must independently admit
and verify that index role. The schema codec returns metadata and no row or
index witness.

## Verification obligations

Check independent bytes for all types, flags, widths and page offsets.
Preserve long names and wide schemas through a multi-page round trip. Exercise
maximum declared widths, duplicate names, malformed flags, interrupted
reads, split scalar fields, budget, identity, stale references and corrupt
successor witnesses. Check the marked count and ordered tuple trailer,
simultaneous unary and composite declarations, out-of-range, duplicate and
nullable members, exact extent and a malformed ordinal before a later failed
page read. Verify owning results after scratch pages are gone.
The [native checks](../../../tests/paged_schema_tests.cpp) cover these codec and
reader obligations.
