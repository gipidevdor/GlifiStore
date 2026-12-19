# File format and recovery {#storage_format}

@tableofcontents

A file database uses a V3 main file and a matching redo write-ahead log.
The conventional names are `database.gsdb` and `database.gsdb.wal`.
The storage owner locks the files, validates the selected root and
publishes one generation at a time. A live transaction can keep the file
owner and its locks after the originating database handle is released.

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
An eligible consolidated BIGINT prefix owns typed column blocks and a
directory of ordinal and version witnesses. A hybrid delta uses row
records. Typed overflow pages carry the identity and exact extent of
their value. Each physical reference is interpreted within the retained
file identity and root epoch.

A transaction can write several tables in one generation. Unchanged
table roots remain reachable. Durable readers pin the file's committed
root. Supported queries can read its pages on demand while later generations
are current. Named-table joins can stage typed inputs and intermediates
on disk. Wide ordered projections can retain comparison keys and
recover the returned rows from private scratch after slicing.
The source of truth for statement-private writes is their checked epoch
and overlay. Eligible unary primary-key writes copy bounded paths in the
V3 graph. A BIGINT UPDATE that
keeps the key installs a replacement row and directory path. An admitted
update on fully consolidated BIGINT data retains the segment and replaces
one directory position with a newer record.
A DELETE installs a tombstone and the repaired index together. Both publish the
new root in the same commit as their page images. Eligible inline TEXT
deletion validates both the row witness and index entry before installing
its replacement directory and index paths.
An eligible singleton INSERT stores one new row and copies the paths that
extend its directory and primary index. The checked table descriptor adopts
the new roots and advances the stable RowId counter in that same commit.

## Write and recovery outcomes

An empty WAL has no pending transaction. A complete V3 WAL contains
a 128-byte header, ordered 16,408-byte frames with complete 16 KiB
after-images and a 32-byte footer. The header binds the base and target anchors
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
main file and groups only consecutive physical page IDs. It writes and
synchronizes each target anchor in turn, then truncates and synchronizes
the WAL. SQL publishes its prepared epoch after those steps succeed.
The macOS backend requests full file synchronization through
`F_FULLFSYNC`. Native fault campaigns verify protocol behavior at
their documented boundaries. Physical durability qualification is tracked
separately. [V3 wire specification](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/storage-v3.md) ·
[Assurance scope](https://github.com/gipidevdor/GlifiStore/blob/main/docs/assurance.md)

Open validates complete redo from the persisted WAL and checks its
binding to the anchors, file extent and successor root before replay.
A bound complete WAL can recover one damaged anchor. The same apply
routine serves validated recovery and scratch-backed commits. It reads an
ordinary window of up to four frames, or 32 in an admitted large staged
plan, validates each admitted physical destination
and can write a contiguous run without copying the after-images. If a
window read fails, it resolves the ordinary-sized windows and frame order.
If a later
frame fails validation, the admitted prefix is settled first and any
earlier transfer error retains precedence.
[WAL transfer model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-bulk-commit-transfer.md)

The SQL open path admits the V3 root and checks catalog names, descriptors
and schemas. A SELECT reads the directory, primary index or value pages
needed for its shape through the retained generation. Cold transactions keep
that generation across later commits. An error in a data page can surface
when a query reaches it.

Native directory faults validate the page envelope and complete directory
body in one checked opening. Generic page callbacks supply bytes to the
ordinary full validator. A short window with an admitted dense native
extent can retain one checked root-to-leaf path and advance over the
selected locators. A complete observed extent after reopen remains tied
to the actual retained epoch and its recorded read allowances.
[Row directory cursor](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-row-cursor.md).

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
| Empty or admitted incomplete WAL | Require two matching checked anchors and their committed root boundary. Retire an admitted incomplete WAL only after those checks succeed. |
| Anchor admission fails or redo is malformed | Preserve the rejected bytes and return a checked error. |
| Earlier file envelope | Reject before opening or modifying its WAL. |

## Reuse and private storage

@ref glifistore::Database::reclaim_pages can certify unreachable addresses
for future V3 commits. It checks the live page graph and uses a bounded,
private census. An older pinned epoch or an active raw page pin can prevent
admission. Success with new credits publishes a generation with the same
logical catalog. The returned count is the number of new Reserve credits.
The main file can reuse those addresses in later commits. Reclamation
preserves its extent. [Reclamation model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-page-reclamation.md)

Private scratch for SQL row staging, sort and result delivery has its own
owner and lifetime. A staged commit can read scratch for its prepared
after-images while it writes the WAL. The admitted WAL and main file are the
recovery authority.
[Private staging model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-private-commit-staging.md)

The full [V3 wire specification](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/storage-v3.md)
defines little-endian fields, page roles, bounds and recovery guards.
[ADR 0049](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0049-v3-bulk-commit-transfer.md)
records the live transfer contract.
