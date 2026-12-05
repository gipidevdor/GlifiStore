# File format and recovery {#storage_format}

A file opened by the current SQL API uses the v2 snapshot container. The main
file and its write-ahead log (WAL) carry the recoverable state of one database.
A complete WAL is bound to the main by a 128-bit file identity. The catalog
payload has its own layout within the container.

## Main file and WAL

@image html snapshot-layout.svg "Physical layout of the current v2 file pair."

[Open diagram as SVG](snapshot-layout.svg)

| Main file region | Encoding |
| --- | --- |
| Root slot 0 | Offset 0, one 16 KiB block. |
| Root slot 1 | Offset 16,384, one 16 KiB block. |
| Logical page `p` | Offset `32,768 + p × 16,384`, with `p` starting at zero. |

A root begins with `GLIFR002` and records the database identity, generation,
logical payload extent and CRC32C. The root also has its own CRC32C. Integers
are encoded explicitly in little-endian order. A logical payload uses no more
than 320 MiB. Any unused bytes in its last page are zero padding. Complete
retained pages beyond the selected page count can remain allocated after a
shrink and lie outside the logical payload.

The WAL is empty after successful retirement. A complete pending WAL has a
128-byte header, zero or more 16,400-byte changed-page frames and a 32-byte
footer. Each frame carries the full 16 KiB after-image and frame metadata.
The WAL binds its base and target generations to the same database identity.
The state transitions and error outcomes are summarized in
@ref runtime_architecture.

## Default catalog payload

An initial generation-zero checkpoint has an empty payload. The default
catalog encoding begins with `GSCAT001`, an 8-byte generation and a 4-byte
table count. It then encodes each table in name order.

| Order | Encoded content |
| --- | --- |
| 1 | Table name, storage mode and column count. |
| 2 | For each column, its name, type tag, nullability and primary-key bits, and a 4-byte type-specific attribute. |
| 3 | Base row count, then base cells grouped by column in schema order. |
| 4 | Delta row count, then delta cells grouped by row in schema order. |

Names and text use length-prefixed byte strings. Each cell has a type tag and
an explicitly encoded payload, with a tag for SQL NULL. The same canonical
encoding applies to eligible native BIGINT in-memory blocks. C++ object layout,
table revision counters and borrowed key witnesses are runtime details.

An opt-in paged catalog can store a bounded `ROW` table with a BIGINT primary
key and its index inside the same v2 container. The internal v3 file foundation
implements separate page and root codecs. Current `Database::open()` and SQL
commit use v2. See @ref database_schema for logical table and column definitions.
