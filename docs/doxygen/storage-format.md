# File format and recovery {#storage_format}

@tableofcontents

A file database uses a V3 main file and a matching redo write-ahead log.
The conventional names are `database.gsdb` and `database.gsdb.wal`.
The storage owner locks the files, validates the selected root and
publishes one generation at a time. A live transaction can keep the file
owner and its locks after the originating database handle is released.
@ref book_storage "Chapter 4 of the architecture book" derives the physical geometry, publication and
recovery invariants and relates them to native evidence.

## Addressing and ownership

@image html snapshot-layout.svg "V3 anchors, checked pages and redo records"

[Open diagram as SVG](snapshot-layout.svg)

Two 16 KiB anchors appear at offsets 0 and 16,384. A V3 anchor binds
the database identity, generation, high water, RootSet and anchor mode.
Mirrored mode retains the original equal-anchor representation.
Alternating mode admits an equal pair or the exact adjacent predecessor
and current anchor. The current anchor occupies its generation-parity
slot and its checked RootSet binds the complete predecessor, including
extent and mode. Keep the main file and WAL together when copying or
moving a closed database with this unequal pair, including an empty WAL.
Alternating installation is accepted for native qualification under
[ADR 0075](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0075-v3-alternating-durable-anchors.md).
The retained 21 and 22 December native comparison campaigns exercised
mirrored anchors. Production-default qualification of alternating mode
requires its own evidence.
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

A checked logical consolidation whose physical placement remains row-backed
advances the table descriptor's revision and consolidated count while sharing
its schema, directory, primary index, row and overflow references with the
predecessor. [Retained row placement](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0076-v3-retained-row-placement.md).

Compact directory leaves use 33-byte entries and retain complete RowIds and
versions, while existing 48-byte leaves remain readable. The inline BIGINT
row carrier admits lossless signed 32-bit and narrow signed 16-bit modes
with the checked full-width exception described in the wire specification.
The relative RowId page-slot mode can encode a slot in six bytes when the
version and identity span satisfy its exact admission rule. Column segments
can pack adjacent witnesses or column groups while retaining their logical
coordinates. These representations preserve the logical SQL byte charges.
New wire modes have explicit compatibility and qualification obligations.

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

A composite primary key of exactly two nonnullable BIGINT members has a
physical V3 index in its declared member order. Representation 3 uses
tag 13 and degree 2 with 16-byte keys, 582 leaf entries or 452 branch
entries per page. Complete logical replacements construct the tree together
with the row directory. An ordered row-backed DELETE can preserve survivor
records and an eligible selected UPDATE can copy the row and index paths
while retaining the original RowId. A checked physical placement change can
retain the qualified root. Simple exact equality probes resolve both member
values against the live row. Exact construction or independently checked
checkpoint evidence can establish a pair absence under its particular
registered owner. A lazy reopened owner requires independent confirmation.
Other compound domains retain their ordinary checked constraint path.
Pair prefix/range probes, general typed sparse compound histories and
secondary-index DDL remain open.
[BIGINT pair index](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0095-v3-bigint-pair-primary-index.md).
[Pair publication witness](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0101-v3-pair-publication-witness.md).

## Write and recovery outcomes

An empty WAL has no pending transaction. Ordinary and retained complete redo records contain
a 128-byte header, ordered logical frames with complete 16 KiB
after-images and a 32-byte footer. Ordinary framing stores 16,408 bytes
per frame. Compact resident framing stores its exact prefix and used page
bytes under the same complete logical checksum. The header binds the base and target anchors
to the same database identity. Checksums cover the admitted records
and frame ordering. They detect corruption and supply no authentication.

Before arming the WAL, the file owner checks page identities, positions,
checksums and the successor root boundary. The commit plan owns the
immutable after-images for the synchronous call. The file owner writes
ordered frame prefixes alongside borrowed page images in bounded windows.
Small admitted alternating commits can use compact resident WAL framing.
The stored stream retains each complete page header and payload, removing
only checked zero suffixes while retaining complete logical checksums,
the same logical quota and ordered full after-images. Recovery reconstructs
and verifies those bytes before installation.
[Compact resident redo model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-compact-resident-wal.md).
Large catalog plans stage their after-images in a quota-bounded unlinked
file. Small commits retain their in-memory after-images. After the epoch and
page-pin checks, a new RootSet can reuse the address of the predecessor of the
current committed RootSet.
The catalog writer stages eligible inline BIGINT records in one bounded
scratch buffer per active row page.
After synchronizing the complete WAL, it installs the same images in the
main file and groups only consecutive physical page IDs. In alternating
mode it writes and synchronizes the target parity slot and retains the
exact base anchor in the other slot. Mirrored mode also writes and
synchronizes the second target anchor. Both then truncate and synchronize
the WAL. SQL publishes its prepared epoch after those steps succeed.
This gives three mandatory full file syncs in the ordinary alternating
commit and four in mirrored mode. Complete redo recovery can restore
equal target anchors. [Alternating anchor model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-alternating-durable-anchors.md).
An optional small-redo profile appends a checked consecutive prefix of
up to eight records within a 1 MiB logical and physical budget. Each
acknowledged commit still fully synchronizes WAL and home images. The
third synchronization is amortized across prefix retirement. An explicit
`Database::checkpoint()` settles the installed prefix, including while
older SQL snapshots are pinned. Open checks the entire retained prefix,
replays the newest complete admissible record and retires the log.
[Retained redo model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-retained-redo-prefix.md).
The separate optional deferred-home profile uses checked publication mode 4.
A bounded prefix admits strictly fresh successors, synchronizes complete redo
and finishes home transfers before acknowledgement. The original main anchors
remain stable until checkpoint. Recovery validates and replays every complete
record before synchronizing the latest home boundary and retiring WAL.
[Deferred home model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-deferred-home-checkpoint.md).
The optional large fresh-tail intent profile begins at 4,096 eligible
fresh frames with the target RootSet as the final page. The writer
fully synchronizes a small prepared WAL record, transfers and fully
synchronizes the complete fresh main tail, appends and synchronizes a
separate commit seal, synchronizes the target parity anchor, and retires
the WAL with its own synchronization. The sealed sidecar occupies 16 KiB
plus 48 bytes and contains no second copy of the complete data pages.
The full logical WAL quota remains in force. An unsealed intent can
authorize truncation of a provisional tail only above its exact intact base.
A sealed intent requires the actual complete checked tail and ordered
digest. Recovery repairs anchors and retires the sidecar without rewriting
the durable tail. Both ordinary redo and the optional large profile preserve
the same ordinary acknowledged home-installation boundary.
[Fresh-tail intent model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-tail-intent.md).
The metadata-only COW intent admits a strictly fresh extension
with a checked 160-byte WAL record. The complete virtual full-frame digest
and original logical WAL quota still apply. It requests WAL, main and WAL
full synchronization; the main barrier covers the complete fresh tail and
new parity anchor. The exact independently checked base permits provisional
rollback or complete target recovery while the marker survives. Retirement
is required before acknowledgement in the immediate-retirement profile.
Public SQL enables large fresh-tail admission at 4,096 logical frames by
default, preserving the explicit COW and ordinary controls. A private staging
owner can be released after its last checked physical use. A bounded group of
disjoint primary predicate histories may share the same target generation and
durable publication. Structural erasure groups are admitted on one table.
[COW intent model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-cow-intent.md).
[Group commit model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-bounded-group-commit.md).
[Consuming staged publication](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-consuming-staged-publication.md).
The file gate can be released during a prepared fresh-tail transfer or the
specifically admitted predecessor-RootSet reuse. The writer mutex and checked
image ownership remain held. Readers of protected roots use independent
cache lanes, and the writer reacquires exclusive file metadata ownership
before publication or terminal poison.
[Durable overlap model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-durable-read-overlap.md).
The macOS backend requests full file synchronization through
`F_FULLFSYNC`. Native fault campaigns verify protocol behavior at
their documented boundaries. Physical durability qualification is tracked
separately. [V3 wire specification](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/storage-v3.md) ·
[Assurance scope](https://github.com/gipidevdor/GlifiStore/blob/main/docs/assurance.md)

Open validates complete redo from the persisted WAL and checks its
binding to the anchors, file extent and successor root before replay.
A bound complete WAL can recover one damaged anchor or the exact
alternating base's stale predecessor slot. Recovery repairs that slot
first and synchronizes each target anchor separately before retiring
the WAL. The same apply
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

An admitted existing empty WAL can defer synchronization of the locked WAL
descriptor until the first otherwise admitted commit, before arm or any
WAL modification. Directory synchronization remains at open. Failure at the
deferred boundary returns a definite rejection and preserves the pending
obligation for retry. A newly created sidecar, incomplete WAL clear or
complete redo retains its own synchronization protocol.
[Deferred synchronization](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0071-v3-defer-empty-wal-sync.md)

Native directory faults validate the page envelope and complete directory
body in one checked opening. Generic page callbacks supply bytes to the
ordinary full validator. A short window with an admitted dense native
extent can retain one checked root-to-leaf path and advance over the
selected locators. A complete observed extent after reopen remains tied
to the actual retained epoch and its recorded read allowances.
[Row directory cursor](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-row-cursor.md).

Counted `GVD3` branches use mode 2 at byte 7 of the existing 16-byte role
prefix. Each 32-byte slot stores its lower RowId fence, qualified child ID
and birth, and inclusive live count through the child, in little endian.
The capacity is 509 children. Mode-0 branches retain 679 children, and
the mode-1 compact leaf retains 494 entries. A child can contribute zero
live rows when its entries are tombstones. A reached page checks prefix
monotonicity and the numeric identity intervals; a verified complete
directory or canonical construction lineage establishes exact counts.
The ranked lookup validates the reached path and derives the zero-based
encounter rank of a live RowId without reading any skipped sibling payload.
Existing uncounted branches remain readable and conservative; complete
construction emits the new mode, which older implementations reject
when they encounter it.
[Counted directory model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-order-statistic-row-directory.md) ·
[ADR 0091](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0091-v3-counted-row-directory.md).

Operations using resident SQL owners recover the checked catalog including
its consolidated prefix. They decode eligible inline `BIGINT NOT NULL`
rows into privately admitted packed slots or bounded consolidation tiles.
Both readers check row page ownership, slot geometry and overflow data.

| Outcome | File behavior |
| --- | --- |
| Preparation rejected | The previous roots remain acknowledged. Retirement of an already installed prefix may settle its sidecar before a new transaction arms. |
| Commit acknowledged | New SQL readers can acquire the published generation. Existing pinned readers keep their view. |
| Failure after WAL arm | The owner returns `indeterminate` and requires reopen. |
| Complete, bound ordinary redo on open | Validate the complete redo stream and its target root boundary before applying any frames. Install the same target even if a prefix was already written. |
| Empty or admitted incomplete WAL | Require equal checked anchors or the exact adjacent alternating pair at its required parity with existing WAL. Check the stable extent and selected root, and match a reached complete incomplete-WAL header to the selected base. Retire only after those checks succeed. |
| Prepared fresh-tail intent | Verify the exact stable base and provisional extent. Roll back only that unsealed fresh tail and synchronize the base before retiring the intent. |
| Sealed fresh-tail intent | Verify the actual exact complete tail and digest with the base and target anchor/RootSet authority. Repair and synchronize the anchors and retire the WAL. |
| Metadata-only COW intent | Verify the exact surviving base and provisional extent. A complete checked digest permits target parity-anchor repair; incomplete or invalid fresh content permits rollback of only the admitted provisional tail. Reached actual I/O failures or contradictions reject. Synchronize the settled main before retiring the marker. |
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

@ref glifistore::Database::release_unreachable_space performs a separate
physical-space operation after full checkpoint. The current anchor and peer,
predecessor witnesses, existing credits, and the complete union of both checked
content graphs remain protected. Only absent physical page intervals can become
sparse under the existing exclusive file authority. Each absent image can read
as zero on subsequent open. A hole provides no content authority, durable
credit or allocator permission. The logical file size, anchor generation and
V3 encoding stay fixed. [Physical maintenance model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-unreachable-space-release.md)

Private scratch for SQL row staging, sort and result delivery has its own
owner and lifetime. A staged commit can read scratch for its prepared
after-images while it writes the WAL. The admitted WAL and main file are the
recovery authority.
[Private staging model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-private-commit-staging.md)

The full [V3 wire specification](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/storage-v3.md)
defines little-endian fields, page roles, bounds and recovery guards.
[ADR 0049](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0049-v3-bulk-commit-transfer.md)
records the live transfer contract.
