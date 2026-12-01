# V3 schema stream [I]

- Requirement `GFS-FINAL-PAGED-HTAP-001`
- Authority [ADR 0030](../../adr/0030-v3-typed-pages-and-offline-publication.md) · [Storage v3](../storage-v3.md) · [Table descriptor](v3-table-descriptor.md)

## State and modes

`Q = {Input, Definition, Image, Head, Reading, Checked, Visible, Rejected}`.
The definition encoder borrows a table name and positional `Column` definitions,
checks shape, keys and a byte budget, and returns exact owning stream bytes.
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
columns. The reader retains the decoded definition and one scratch chunk. Its
byte budget charges stream bytes. C++ column objects and the bounded lookup
set add metadata overhead. The allocator failure outcome is `limit`.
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

The stream begins with a name length (`u32`) and column count (`u32`), followed
by exactly the table name bytes. Names have positive length at most 1 MiB and
preserve every byte. The positive column count is at most 10,000. These bounds
match the legacy decoder and are independent of page size. Column definitions
follow in SQL ordinal order, each with a 12-byte prefix followed by its name.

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
by byte equality. A primary
key is unique in the schema and cannot be nullable. No bytes follow the last
column. The name stream's type and constraint rules preserve the admitted
legacy schema. The logical catalog binds the exact table name and stable
`TableId` to the schema root and version. The scope of this model ends at the
typed definition and its stream images.

## Verification obligations

Check independent bytes for all types, flags, widths and page offsets.
Preserve long names and wide schemas through a multi-page round trip. Exercise
maximum declared widths, duplicate names, malformed flags, interrupted
reads, split scalar fields, budget, identity, stale references and corrupt
successor witnesses. Verify owning results after scratch pages are gone.
The [native checks](../../../tests/paged_schema_tests.cpp) cover these codec and
reader obligations.
