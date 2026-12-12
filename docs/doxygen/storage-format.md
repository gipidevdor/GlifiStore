# File format and recovery {#storage_format}

@tableofcontents

A file database uses a V3 main file and a matching redo write-ahead log.
The conventional names are `database.gsdb` and `database.gsdb.wal`.
The storage owner locks the files, validates the selected root and
publishes one generation at a time.

## Addressing and ownership

@image html snapshot-layout.svg "V3 anchors, checked pages and redo records"

[Open diagram as SVG](snapshot-layout.svg)

Two 16 KiB anchors appear at offsets 0 and 16,384. A V3 anchor binds
the database identity, generation, high water and current RootSet.
Physical page IDs start at one after the anchors. A page reference
includes its birth generation. The page envelope binds its identity,
kind, extent and checksum to that reference. Unused bytes are zero.

The RootSet points to the catalog. A table descriptor binds a table
and schema identity to its row directory and unary index roots. The
directory binds stable RowIds to row records or segment positions.
A consolidated BIGINT prefix owns typed column blocks and a
directory of ordinal and version witnesses. A hybrid delta uses row
records. Typed overflow pages carry the identity and exact extent of
their value.

A transaction can write several tables in one generation. Unchanged
table roots remain reachable. Durable readers pin the file's committed
root. Supported queries read its pages after open and after every
later commit. Named-table joins can stage typed inputs and intermediates
on disk. Wide ordered projections can retain comparison keys and
recover the returned rows from private scratch after slicing.
Private writes and resident operators acquire their
checked SQL view of the same generation. Eligible single-row writes by a
BIGINT primary key copy bounded paths in the V3 graph. An UPDATE that
keeps the key installs a replacement row and directory path. An admitted
update on fully consolidated BIGINT data retains the segment and replaces
one directory position with a newer record.
A DELETE installs a tombstone and the repaired index together. Both publish the
new root in the same commit as their page images.
An eligible singleton INSERT stores one new row and copies the paths that
extend its directory and primary index. The checked table descriptor adopts
the new roots and advances the stable RowId counter in that same commit.

## Write and recovery outcomes

An empty WAL has no pending transaction. A complete V3 WAL contains
a 128-byte header, ordered page frames with complete after-images
and a 32-byte footer. The header binds the base and target anchors
to the same database identity. Checksums cover the admitted records
and frame ordering. They detect corruption and supply no authentication.

Before arming the WAL, the file owner checks page identities, positions,
checksums and the successor root boundary. The commit plan owns the
immutable after-images for the synchronous call. The file owner writes
ordered frame prefixes alongside borrowed page images in bounded windows.
Large catalog plans stage their after-images in a quota-bounded unlinked
file. Small commits retain their in-memory after-images. After the epoch and
page-pin checks, a new RootSet can reuse the address of the predecessor of the
current committed RootSet.
The catalog writer stages eligible inline BIGINT records in one bounded
scratch buffer per active row page.
After synchronizing the complete WAL, it installs the same images in the
main file and groups only consecutive physical page IDs.
Each target anchor is written and synchronized before the WAL is
truncated and synchronized. SQL then publishes its prepared catalog.

Open validates complete redo from the persisted WAL and checks its
binding to the anchors, file extent and successor root before replay.
A bound complete WAL can recover one damaged anchor.
The SQL open path admits the V3 root and checks
catalog names, descriptors and schemas. A supported SELECT reads the
directory, primary index or requested row pages through the retained
generation. Cold transactions keep that generation across later commits.
An error in a data page can surface when a query reaches it.

Operations using resident SQL owners recover the checked catalog including
its consolidated prefix. They decode eligible inline `BIGINT NOT NULL`
rows into privately admitted packed slots or bounded consolidation tiles.
Both readers check row page ownership, slot geometry and overflow data.

| Outcome | File behavior |
| --- | --- |
| Preparation rejected | The previous roots and WAL remain unchanged. |
| Commit acknowledged | New SQL readers can acquire the published generation. Existing pinned readers keep their view. |
| Failure after WAL arm | The owner returns `indeterminate` and requires reopen. |
| Complete, bound WAL on open | Validate the complete redo stream and its target root boundary before applying any frames. Install the same target even if a prefix was already written. |
| Empty or admitted incomplete WAL | Require two matching checked anchors and validate their committed root boundary. |
| Anchor admission fails or redo is malformed | Preserve the rejected bytes and return a checked error. |
| Earlier file envelope | Reject before opening or modifying its WAL. |

The full [V3 wire specification](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/storage-v3.md)
defines little-endian fields, page roles, bounds and recovery guards.
[ADR 0049](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0049-v3-bulk-commit-transfer.md)
records the live transfer contract.
