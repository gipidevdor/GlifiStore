# ADR 0047 Composite primary keys in the ordinary catalog

## Status

Accepted for implementation.

## Context

The catalog associates an existing unary primary key with a flag on its
column. SQL table constraints can declare an ordered list of column names.
A composite requires uniqueness on their complete tuple, visible to both
transactions and recovery. The ordinary catalog already owns boxed and
native row layouts and supplies the durability boundary for both.

## Decision

An ordinary catalog table whose storage byte sets bit 7 carries an ordered
primary-key descriptor after its column definitions and before the base row
count. The lower seven bits retain the storage mode. The descriptor contains
a little-endian 16-bit count followed by that many little-endian 16-bit
column ordinals. Admit at least two distinct non-null ordinals in the
declared schema and reject any unary flag in a tagged table. A table without
the tag keeps its existing encoding, including unary key flags, generation
position and row bytes. The previous decoder rejects the tagged storage byte.

Key identities follow the SQL scalar comparison rules and the order in
the table constraint. The ordinary catalog persists and revalidates the
complete key with the existing WAL and publication authority. The
experimental scalar paged SQL path continues to require a unary BIGINT
key. A composite uses the ordinary durable path. Offline conversion into
the current paged schema checks admission before creating its destination.

## Consequences

New readers can open existing untagged catalogs. A catalog with a composite
requires a reader that understands its descriptor. No new file or
transaction authority is introduced. A future paged tuple index requires
its own checked ordering and reference refinement before changing that
admission boundary.

[Composite key operational model](../spec/models/composite-primary-key.md)
