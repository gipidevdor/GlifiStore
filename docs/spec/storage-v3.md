# GlifiStore paged container v3

- Status [I] active native SQL persistence with planned extensions identified by profile
- Requirement GFS-FINAL-PAGED-HTAP-001
- Decision [ADR 0024](../adr/0024-final-paged-htap.md)
- Operational model [final paged HTAP](models/final-paged-htap.md)

The main file and one redo WAL form the durable database. Both paths follow
the existing single-owner platform contract. The outer format describes page
addressing, the committed root reference, and redo ordering. The RootSet page
binds the catalog root, reusable and retired extent ledger roots, and up to
256 ordered allocator credit IDs in one committed generation. Page and tree
codecs define the contents of the reachable objects. SQL opens and writes
V3 through the [public publication model](models/v3-public-sql-publication.md).
The active allocator uses Reserve credits and a predecessor RootSet witness.
Active reusable-space and retirement trees are reserved for the final
profile. The current owner rejects a nonnull ledger root before write or
replay. [Final profile](models/final-paged-htap.md)
The [V3 file foundation](models/v3-file-foundation.md) implements the canonical
envelopes and append-only write and replay. The
[durable reserve profile](models/v3-durable-reserved-credits.md) admits
noncontiguous reuse of explicitly reserved addresses. The [RootSet retirement
profile](models/v3-root-set-retirement.md) admits reuse of the immediate
predecessor's address for a new RootSet after its reader horizon closes.
[Explicit reclamation](models/v3-page-reclamation.md) publishes Reserve
credits at addresses outside a checked base graph.

## Encoding and address admission

Integers in the outer records below are unsigned little-endian fields.
Each record is encoded by field width, independent of C++ object layout.
Role-specific codecs define the typed scalar payloads. CRC32C uses the
Castagnoli polynomial. When computing a CRC for a record, its own checksum
field is zero. The stored CRC fields of nested
records participate in enclosing checksums. Reserved bytes and unused payload
bytes are zero. The file identity is a nonzero 128-bit binding token stored
as two 64-bit words. It binds files and pages and supplies no authentication.

Let `B = 16384` and `A = 32768`. Page IDs are one-based and occupy full pages
at `offset(id) = A + (id - 1) * B`. For an inclusive high-water mark `H`,
the logical end is `A + H * B`. Admission requires that the full-page end
fit a signed 64-bit file offset as well as the configured file limit and
the native file API range. Bound the factors before multiplication or
conversion. The resulting representational maximum is
`floor((INT64_MAX - A) / B)` pages. Admission establishes addressability.
Actual file size, quota, available space and platform qualification constrain
practical capacity independently.

| Active internal default | Bound |
| --- | ---: |
| Main byte quota | `INT64_MAX` |
| Addressable page IDs within that quota | 562,949,953,421,309 |
| WAL byte quota | 1 GiB |
| WAL frames in one transaction at that quota | 65,440 |
| Cached page frames per file owner | 64 |
| Raw page pin budget per file owner | 256 |
| Registered root epochs per file owner | 4,096 |

These are storage limits. The public SQL open uses the default pager and
has independent schema, row, cell, byte, work and output limits.
The [client limits](client-semantics-v1.md) and
[capacity witness](capacity-performance-targets.md) describe their scope.

A `PageRef` is `(id u64, birth u64)`. `(0, 0)` is the only null reference.
A nonnull reference has positive fields, `id <= H` for its owner, and
`birth <= generation` of that owner. Cache keys include file identity, ID
and birth. Validation compares the reference against the accessed page
header before examining its role payload. Reuse issues a new birth and
cannot satisfy a stale reference. Data extents are full pages. Normal
commits keep `H` monotone and stable main length equal to `A + H * B`.
During replay a torn extension can be shorter than the admitted target
extent and is repaired by the complete WAL.

## Main superblocks

Two full-size anchored superblocks occupy offsets 0 and 16384. Mirrored
mode (0) uses equal stable anchors. Alternating mode (1) can use either an
equal pair or an adjacent-generation pair, with the current anchor in
slot `generation % 2` and its exact predecessor in the other slot.
Each anchor has the following representation.

| Offset | Bytes | Field |
| --- | ---: | --- |
| 0 | 8 | ASCII `GLIFR003` |
| 8 | 4 | Version `3` |
| 12 | 4 | Page bytes `16384` |
| 16 | 8 | Committed generation |
| 24 | 8 | Inclusive high-water page ID `H` |
| 32 | 16 | Database identity, low word then high word |
| 48 | 16 | Committed RootSet reference |
| 64 | 4 | CRC32C of the full anchor |
| 68 | 1 | Anchor mode, 0 mirrored or 1 alternating |
| 69 | 16315 | Reserved zero |

At generation zero, `H` is zero, the RootSet reference is null and mode
is zero. At every
positive generation the root reference is nonnull and its birth equals the
committed generation. A root descriptor in the WAL carries the same generation,
high-water, RootSet coordinates and mode, with the database identity in the
shared WAL header. At generation zero there is no RootSet page to read. For a
positive generation, validate the RootSet and each nonnull catalog, reusable
or retirement root page named directly in it. The RootSet body has a 72-byte
prefix, with mode repeated at byte 66 and zero bytes 67 through 71, followed
by its bounded eight-byte Reserve credit entries. Mode zero retains its
optional 16-byte immediate predecessor reference. Mode one requires a
32-byte suffix for generations greater than one: predecessor reference,
little-endian u64 predecessor high water, one mode byte and seven zero
bytes. At generation one the absent suffix identifies the canonical empty
predecessor with the same database identity. An alternating RootSet binds
the exact predecessor anchor and its extent. The predecessor page is checked
independently of the catalog and its historical descendants. With this
additional witness, the root boundary
uses at most five data pages apart from the two anchors and any necessary WAL replay.
The mode-zero wire representations and acceptance rules remain compatible.
[Alternating anchors](models/v3-alternating-durable-anchors.md).
Deeper validation follows the [operational model](models/final-paged-htap.md).
An invalid page or graph edge returns `corruption`. The selected generation
remains the authority for acknowledged SQL state. SQL open also reads and
checks the catalog metadata. Checked payload traversal happens on demand,
or during operations that explicitly require a full graph proof.
[SQL file admission](models/v3-sql-file-admission.md) ·
[Catalog accounting](models/v3-paged-catalog-accounting.md)

## Full-page images

Every data page begins with this 64-byte header. Checks cover the entire
16 KiB image, including padding after the admitted role payload.

| Offset | Bytes | Field |
| --- | ---: | --- |
| 0 | 4 | ASCII `GSP3` |
| 4 | 2 | Page kind |
| 6 | 2 | Page flags, zero in this profile |
| 8 | 8 | Physical page ID |
| 16 | 8 | Positive birth generation |
| 24 | 16 | Database identity |
| 40 | 4 | Role payload bytes, at most `B - 64` |
| 44 | 4 | CRC32C of the full page image |
| 48 | 16 | Reserved zero |
| 64 | admitted length | Role payload |
| remainder | variable | Zero padding |

| Kind | Role |
| ---: | --- |
| 1 | RootSet |
| 2 | Allocator reservation image |
| 3 | Catalog tree node |
| 4 | Reusable-space tree node |
| 5 | Pending-retirement tree node |
| 6 | Row-directory tree node |
| 7 | Typed row data page |
| 8 | SQL index tree node |
| 9 | Segment manifest node |
| 10 | Typed column block |
| 11 | Overflow chunk index node |
| 12 | Overflow data chunk |
| 13 | Segment column directory |

Kind 2 uses zero payload to initialize a newly exposed unused allocator credit.
Only the allocator can consume such credits. The other roles use their checked
codecs. The role payload is at most 16,320 bytes. Existing typed cell encoding
and tree invariants remain reusable, while v3 node slot and payload capacities
follow this envelope. Unassigned kinds and role mismatches reject before using
any count, length, offset or child ID from the payload.

| Reachable object | Checked role contract |
| --- | --- |
| Catalog, table metadata and schema | [Name tree](models/v3-catalog-name-tree.md), [table descriptor](models/v3-table-descriptor.md) and [schema stream](models/v3-schema-stream.md) |
| Stable RowId, visible version and exact live rank | [Row directory cursor](models/v3-row-cursor.md), [counted directory branches](models/v3-order-statistic-row-directory.md) and [row records](models/v3-row-pages.md) |
| SQL scalar values and out-of-row data | [Typed row values](models/v3-row-values.md), [compact BIGINT rows](models/v3-compact-bigint-rows.md), [narrow BIGINT rows](models/v3-narrow-bigint-rows.md), [overflow chunks](models/v3-overflow-leaf.md) and [contiguous TEXT descriptors](models/v3-contiguous-overflow.md) |
| Unary and two-member BIGINT physical primary-key index | [Primary index](models/v3_primary_index.md) · [BIGINT pair](models/v3-bigint-pair-primary-index.md) |
| Consolidated BIGINT prefix | [Segment, column directory, witness and block codecs](models/v3-durable-column-segments.md) |

An immutable root epoch keeps its generation's references valid while the
reader owns it. A reached page must match the admitted image identity,
birth and role before the caller can interpret its payload. The current
profile can reuse checked credits and rotate one predecessor RootSet when
its reader horizon permits. Explicit reclamation proves that selected
addresses are outside the current graph and protected roots, then publishes
them as Reserve frames in ascending physical order. The main extent remains
unchanged. [Root epochs](models/v3-root-epochs.md) ·
[RootSet retirement](models/v3-root-set-retirement.md) ·
[Reclamation census](models/v3-page-reclamation.md)

Checked physical release can deallocate unreachable page ranges on an admitted
native sparse filesystem after checkpoint. The byte stream at a released dead
address may be all zero. Neither an allocation permission nor a new page role
can be inferred from its previous bytes or the sparse representation. Root
addresses, both actual anchor graphs, predecessor witnesses, credits and live
reader horizons remain protected. The logical extent is unchanged. See
[explicit unreachable space release](models/v3-unreachable-space-release.md).

### Counted row-directory branches

The role-6 `GVD3` prefix contains the table owner, admitted slot count,
height at byte 6 and encoding mode at byte 7. Mode 0 retains the ordinary
branch (height nonzero, 24-byte slots) and older leaf encoding (height zero,
48-byte slots). Mode 1 retains the compact 33-byte leaf. Mode 2 admits a
nonzero-height branch with 32-byte slots following the 16-byte role prefix.

| Slot offset | Bytes | Little-endian field |
| ---: | ---: | --- |
| 0 | 8 | Inclusive minimum RowId of the child |
| 8 | 8 | Child physical page ID |
| 16 | 8 | Child birth generation |
| 24 | 8 | Inclusive cumulative live count through this child |

Prefixes are nondecreasing. Their checked differences describe individual
child live counts, including zero for an all-tombstone subtree. The count
is bounded by the ordered child identity interval, and exact descendant
equality must be independently verified before using a skipped prefix.
The counted branch capacity is 509 slots, compared with 679 in mode 0;
compact leaves retain their capacity of 494 entries. Complete directory
construction emits counted branches. Path copies retain the admitted
existing branch mode and derive changed counts from reached children.
Earlier mode-0 files remain readable. An implementation without mode 2
rejects a reached counted branch. The pager and WAL format versions remain
V3. [Counted directory decision](../adr/0091-v3-counted-row-directory.md) ·
[Rank authority](models/v3-order-statistic-row-directory.md).

### Fixed-width pair primary index

Role 8 retains the 24-byte node prefix and the 12-byte leaf or 20-byte
branch slot. Representation version 3 binds exactly two nonnullable
BIGINT primary-key members to their owning table and schema. The key type
tag at byte 19 is 13, the little-endian version at byte 20 is 3 and the
little-endian degree field at byte 22 is 2. A key occupies 16 bytes, with
the signed 64-bit little-endian members in declared key order. All comparisons
use lexicographic signed order. The leaf and branch capacities are 582 and
452 entries respectively. External slots are excluded in this mode.

Complete logical replacement emits an index private to the successor
generation. An ordered row-backed DELETE can retain unchanged records and
rebuild the surviving tuple tree. An exact single-row erasure can copy the
qualified directory and tuple-index paths after complete ordinary selection
and predecessor admission. The [pair-index refinement](models/v3-pair-index-refinement.md)
defines the shared fixed-key mutation and owner-bound absence proofs.
Layout-only consolidation can retain
its qualified root. Compound-key files with a null index root retain their
ordinary checked constraint route. Existing scalar versions 1 and 2 have
unchanged wire contracts. Readers that predate mode 3 reject a reached pair
node. Other tuple domains, prefix and range strategies, general incremental
pair updates and separately declared secondary indexes remain open.
[Pair index decision](../adr/0095-v3-bigint-pair-primary-index.md) ·
[Operational model](models/v3-bigint-pair-primary-index.md).

## WAL wire records

The ordinary WAL is empty or holds one pending transaction. The optional
retained-redo profile holds a bounded installed prefix, possibly followed
by one incomplete successor. The deferred-home profile holds a bounded
fresh redo chain whose final checkpoint can lag the acknowledged generation.
The optional large fresh-tail intent
holds one prepared or separately sealed transaction with its full images
at checked main-file destinations. The optional metadata-only COW intent
holds one 160-byte checked provisional record. A complete ordinary or retained redo
record has a 128-byte header, the ordered distinct frames, and a 32-byte footer.
The logical complete byte length is `160 + frame_count * (24 + B)`.
Ordinary mode stores this complete length. Compact resident mode stores
only the canonical used-page prefixes described below, under the same
logical quota.
`frame_count` is positive and at most the target high-water mark. Check all
arithmetic in the signed file-offset domain and the configured WAL byte
quota before admission. The host API and storage quota may impose further
limits. If an admitted existing header requires more than the current recovery
quota, open returns `limit` before further WAL validation and preserves both
files. An internal reopen may use a sufficient quota. Validation and replay
stream through fixed windows. The checked old-address prefix has at most
256 entries, and all newly allocated frame destinations follow from their
ordinal in the contiguous tail. Neither case needs a frame index sized to the
whole WAL. The live writer's private scratch supplies after-images before
WAL arm. The admitted durable redo governs recovery after reopen.

| Header offset | Bytes | Field |
| --- | ---: | --- |
| 0 | 8 | ASCII `GLIFW003` |
| 8 | 4 | Version `3` |
| 12 | 4 | Page bytes `16384` |
| 16 | 8 | Base generation |
| 24 | 8 | Target generation, exactly base plus one |
| 32 | 8 | Base high-water page ID |
| 40 | 8 | Target high-water page ID |
| 48 | 16 | Base RootSet reference |
| 64 | 16 | Target RootSet reference |
| 80 | 8 | Frame count |
| 88 | 16 | Database identity |
| 104 | 4 | Whole-header CRC32C |
| 108 | 1 | Base anchor mode |
| 109 | 1 | Target anchor mode |
| 110 | 1 | WAL framing mode (0 full, 1 compact resident) |
| 111 | 1 | Publication mode (0 ordinary redo, 1 retained prefix, 2 sealed fresh-tail intent, 3 metadata-only COW intent, 4 deferred home checkpoint) |
| 112 | 8 | Compact stored frame extent, zero in full mode |
| 120 | 8 | Reserved zero |

In ordinary mode frame `i` starts at `128 + i * (24 + B)`. Each logical
frame contains the following fields immediately before the full after-image.

| Frame offset | Bytes | Field |
| --- | ---: | --- |
| 0 | 8 | Target physical page ID |
| 8 | 8 | Target page birth generation |
| 16 | 4 | Whole-frame CRC32C, including the after-image |
| 20 | 4 | Reserved zero |
| 24 | 16384 | Complete v3 data page |

IDs increase strictly and lie in `[1, target H]`. Each image header matches
frame ID, birth and WAL identity. Every frame birth equals the target generation.
A frame writes a newly allocated page with reuse admitted by the base allocator and its
retention and credit rules. Reader-visible base pages and their immutable
metadata remain intact. Every newly exposed ID in `(base H, target H]`
has a logical full frame, including canonical Reserve pages for unused tail credits.
The target RootSet has a fresh frame and its identity, ID, role and birth
agree with the target anchor. Framing a reused ID requires the same
allocation proof as the commit path. In the predecessor profile the old
address can be framed only as the target RootSet and the target witness must
name the base root. The base RootSet remains intact throughout installation.
A reclamation WAL contains the unchanged catalog's successor RootSet and
one or more canonical Reserve frames at previously exposed addresses.
The checked base graph must exclude every reclaimed address before arm and
before replay.
A generation can leave other admitted pages unframed and reference them by
their committed incarnation.

| Footer offset | Bytes | Field |
| --- | ---: | --- |
| 0 | 8 | ASCII `GLIFEND3` |
| 8 | 8 | Target generation |
| 16 | 8 | Frame count |
| 24 | 4 | CRC32C of the exact stored header and ordered complete logical frame bytes, excluding footer |
| 28 | 4 | Whole-footer CRC32C |

Mode 1 is allowed for alternating targets with two to 32 resident frames,
where removing the checked page zero suffixes saves at least one full
page. It stores each existing 24-byte prefix, 64-byte page header and
exact declared page payload consecutively. Its header records the sum
of the stored frame extents. Recovery checks the complete stored extent,
reconstructs omitted zero suffixes, validates the original full-page and
frame CRCs and the footer over the compact header and complete logical
frames. At most 33 checked offsets identify the compact frames. The
ordinary logical WAL quota and durable ordering remain in force.
See [compact resident redo](models/v3-compact-resident-wal.md).

The stored footer values must agree with the admitted header. After-image
CRC, frame CRC and the ordered CRC have separate domains. The ordered CRC
detects accidental omissions, substitutions or reordering across the
transaction. The file contains exactly the declared records.

Retention mode 1 admits alternating targets without renewed or consumed
Reserve credits. It binds a checked consecutive prefix of at most eight
records, at most 1 MiB cumulative logical full-record bytes and physically
padded extent, further limited by the actual WAL quota. Each record starts
at a 16 KiB boundary and uses checked zero padding after its footer. Its
successor's base is exactly the preceding target. A short incomplete
successor has no publication authority. A malformed complete record or
noncanonical padding rejects. See [retained redo prefix](models/v3-retained-redo-prefix.md).

Publication mode 2 admits a single fresh-tail intent for an alternating
target. Its exact full-image count equals the target high-water minus
the base high-water. The fresh RootSet is the final address. The checked
base and target allocation ledgers and Reserve credit sets are empty.
The current optional public dispatch begins at 4,096 frames. At final
preparation, a fresh root is preferred only within the already admitted
main and WAL allowances, and ordinary root reuse remains available.

The prepared metadata consists of the original 128-byte header followed
directly by the original 32-byte footer. Its ordered CRC32C covers the
header and complete virtual ordered frames. Physical zero padding extends
the prepared metadata to the 16 KiB boundary before its full
synchronization. The logical full-record quota still governs admission.
Only after the actual complete fresh tail has been checked and fully
synchronized does the writer append this 48-byte commit seal at offset
16384.

| Seal offset | Bytes | Field |
| --- | ---: | --- |
| 0 | 8 | ASCII GLIFCOM3 |
| 8 | 8 | Target generation |
| 16 | 8 | Full logical frame count |
| 24 | 8 | Target high-water page ID |
| 32 | 4 | Ordered full-image CRC32C |
| 36 | 4 | CRC32C of the exact 160 prepared metadata bytes |
| 40 | 4 | Whole-seal CRC32C, with this field zeroed during calculation |
| 44 | 4 | Reserved zero |

The complete sealed physical length is 16,432 bytes. Each reached
padding byte must be zero and a short seal must match the prefix of its
exact canonical bytes. The entire sealed intent is the recovery authority
for the already synchronized main tail. A malformed complete intent,
an inappropriate publication or framing mode, or additional bytes reject.
See [fresh-tail intent](models/v3-tail-intent.md).

Publication mode 3 admits the same strictly fresh, alternating geometry,
empty old and target Reserve credits, complete final RootSet and logical
full-image quota. Its complete physical record is exactly the original
128-byte header and 32-byte footer, with framing mode zero and checksum
over the virtual canonical ordered frames. No padding, frame images, seal
or trailing extension is admitted. Public SQL automatically admits a wholly
fresh extent of at least 4,096 logical frames under the same checked guards
when the large-COW preference is enabled. Explicit COW admits any positive
eligible extent; explicit sealed mode excludes automatic selection. The marker is synchronized before any
fresh main transfer; the target parity anchor and complete transferred
images share one main synchronization. The immediate-retirement profile
retires and synchronizes the marker before acknowledgement. See [COW intent](models/v3-cow-intent.md).

Publication mode 4 uses the complete logical redo and aligned bounded prefix
framing of mode 1. Each record admits only a strictly fresh tail with the
final RootSet, empty credits and ledgers, and an exact predecessor. Records
of other publication modes cannot extend this prefix. Every acknowledged
record is fully synchronized in the WAL and transferred to main; the main
anchor synchronization is deferred until checkpoint or prefix rollover.
Recovery checks all complete records and their target boundaries through
the exact fresh-page overlay, then replays the complete prefix. See
[deferred home checkpoints](models/v3-deferred-home-checkpoint.md).
The optional deferred profile can also retain a completely synchronized
ordinary or metadata-intent publication until explicit checkpoint or the next
arm. Compatible installed mode-1 records may share their existing bounded
prefix in this profile. See [installed redo retirement](models/v3-installed-redo-retirement.md).

## Publication and WAL classification

The existing serialized commit authority prepares all after-images, allocation
evidence and target RootSet before arm. Large catalog plans retain a bounded
resident prefix and stage their after-images in a private, unlinked file.
Both owners use the same logical frame checks and allocation authority.
The admitted physical publication mode selects its recovery protocol.
The [bounded exact-hit group commit](models/v3-bounded-group-commit.md)
may present the union of overlapping compatible row replacements as one
private successor under the same writer. All members acknowledge after that
single complete publication.
[Private commit staging](models/v3-private-commit-staging.md)

Validate target bounds, frames and resources before the native writes.
A pre-arm rejection preserves the acknowledged generation. Retirement of an
already installed prefix can settle its sidecar before a new transaction arms.
Once armed the owner poisons on a returned write or sync failure and reports
`indeterminate`. Ordinary calls require a successful reopen before retry.

For ordinary complete redo, perform these ordered transfers.

1. Truncate the WAL, write the header, frames and footer, then synchronize it.
2. Apply the complete page after-images to main. Write the first target
   anchor to slot `target_generation % 2` and synchronize the main file.
3. In mirrored mode, write and synchronize the other target anchor. In
   alternating mode, retain the exact base anchor in the other slot and
   bind it through the target RootSet's predecessor descriptor.
4. Truncate and synchronize the WAL, then publish the acknowledged target.

An ordinary SQL successor can migrate a checked mirrored base to
alternating mode, and an alternating base requires an alternating successor.
The ordinary alternating commit completes three full native file syncs.
The mirrored commit completes four. Recovery synchronizes the complete
WAL, applies its after-images and repairs both target anchors individually
with the intervening main syncs. Repair the invalid or stale slot first if
present. With one base and one target, preserve the target while replacing
the base. The recovered stable pair contains equal target anchors.
[ADR 0075](../adr/0075-v3-alternating-durable-anchors.md).

In the admitted retained profile, the complete consecutive record is
appended to the installed prefix and the WAL is synchronized before home
installation. The target parity anchor and complete after-images are still
fully synchronized before acknowledgement. Retirement is then deferred.
Explicit checkpoint, quota pressure or an ineligible successor retires the
installed prefix under the same writer authority. The installed home
boundary makes a returned retirement failure definite and retryable; no
new record can arm until the pending empty synchronization succeeds.
[ADR 0081](../adr/0081-v3-retained-redo-prefix.md).

The optional deferred-home profile synchronizes the complete redo record
and installs its fresh pages before publishing the new epoch. It keeps
the original stable base anchors throughout the bounded append prefix.
Checkpoint synchronizes the latest home boundary before retiring the WAL;
the single-successor alternating case needs one main barrier, while a longer
prefix can repair both anchors with two ordered main barriers. A failed
checkpoint remains retryable and blocks the next arm until settled.
[ADR 0093](../adr/0093-v3-deferred-home-checkpoint.md).

For the admitted fresh-tail intent, fully synchronize the prepared
aligned intent, transfer and recheck the complete fresh main tail and
synchronize its data, append and synchronize the commit seal, write and
synchronize the target parity anchor, and retire and synchronize WAL.
An immediate-retirement acknowledgement completes five full synchronization requests,
with complete main images transferred once. The existing stable base
addresses remain intact before and after the seal. A retained prefix
must be drained before a new intent can arm. All other shapes retain
their ordinary publication contract.
[ADR 0084](../adr/0084-v3-tail-intent.md).

### Checked frame transfers

The ordinary WAL writer encodes at most eight frame prefixes per group and
lends the ordered prefixes and immutable images to a positional transfer.
A live resident plan can install its admitted images directly. A scratch-backed
commit and recovery both install from the durable WAL. Ordinary inspection and
installation use windows of up to four frames. An admitted large staged plan
can borrow one private transport buffer for 32 frames during admission and
WAL transfer, then reuse the buffer for installation from the actual WAL.
Within each successful read
window, installation checks each frame and its exact admitted physical
destination. It groups only consecutive destinations, writes singleton runs
through the ordinary positional path, and flushes before a gap or the next
window. Only the complete page image reaches main.

A failed ordinary grouped WAL read is resolved in scalar frame order within that
window. A failed larger window settles the corresponding ordinary windows.
If every fallback read, check and applicable write completes, report
the original grouped-read error. If a later frame fails after a checked
prefix, apply that prefix first and report an earlier prefix transfer failure
if it occurs. The ordered prefix rule also covers allocation failure while
constructing a later diagnostic. A failed install stops before target anchor
publication and WAL retirement.

For `F` frames of `B` page bytes, validation and transfer work is
`O(FB)`. Each successful no-retry WAL inspection or apply pass reads
`ceil(F / 4)` frame windows, apart from the header, footer and boundary
reads required by that pass. The apply pass performs one main transfer per
contiguous run within a window, between `ceil(F / 4)` and `F`. Its
ordinary transport scratch holds four frames; a large staged plan can retain
33 whole-page storage slots for the shared 32-frame window. Synchronization,
wire bytes, anchor order and recovery authority follow the same publication
protocol. [Bounded commit transfers](models/v3-bulk-commit-transfer.md) ·
[Native WAL apply campaign](../../engineering/evidence/native-v3-wal-apply-2026-12-15/README.md)

### Recovery admission

Read both anchors, classify the WAL, and apply these guards in order. An
invalid complete log or inconsistent anchor pair returns `corruption` and
retains the files. A native admission or transfer failure returns the
existing typed outcome for the stage.

| WAL state | Guards and outcome |
| --- | --- |
| Empty or absent | Require two equal valid anchors or, with an existing WAL, an adjacent alternating pair at its required parity with the exact preceding anchor bound by the selected RootSet. Require exact stable main extent and a valid selected RootSet boundary. Open that generation. A divergent pair requires its existing WAL sidecar. |
| Incomplete | A short header, incomplete ordinary redo, or short prepared intent metadata/padding requires the exact unchanged base. Require the admitted stable pair, exact stable main extent and a valid selected RootSet boundary. A reached complete header must bind to the exact selected base anchor. Retire only after this admission. |
| Complete | At least one valid anchor must exactly match base or target. The additional admissible valid peer is the alternating base's exact persisted predecessor while that base anchors its parity slot. Validate the complete archive, base and target extent, consumed allocation authority and target RootSet overlay before writes, including the exact predecessor relation for alternating targets. Synchronize the WAL, replay and repair both anchors in the prescribed order. Replaying an applied transaction repeats the exact target safely. |
| Retained prefix | Validate the bounded canonical records, padding, exact consecutive base/target bindings and unchanged credit authority. The newest complete record and its exact predecessor bind the admitted current main boundaries. Replay the newest record using the ordinary checks, repair anchors and retire the entire sidecar. A short suffix is admitted only at the checked append boundary. |
| Deferred home prefix | Validate every complete record, fresh roles, exact predecessor and target boundary through the bounded overlay, and bind an original-base or latest anchor. Replay every complete record even when home data is absent or torn, synchronize the latest mirrored anchors in guarded order, then retire the sidecar. An incomplete suffix has no new authority. |
| Prepared fresh-tail intent | Require both original stable base anchors, the exact base boundary and empty allocation authority, and an observed main extent between the exact base and target lengths. An absent or canonical short commit seal has provisional-tail authority only. Truncate to the base extent, synchronize main, then retire and synchronize the intent. |
| Sealed fresh-tail intent | Require the exact target extent, ordinary complete-record anchor binding, untouched actual base and predecessor, every fresh target page in exact qualified order, the complete sealed digest and exact target boundary. Verify all before mutation. Synchronize the checked intent and main data, repair and synchronize both target anchors, then retire the WAL. Missing or damaged sealed data rejects. |
| Metadata-only COW intent | Verify the actual untouched base parity anchor, base RootSet and predecessor and bounded provisional extent. With exact complete ordered qualified fresh-tail digest, validate target boundary and repair its parity anchor. With incomplete or invalid provisional images, restore the authorized peer and truncate only the provisional extent; a reached positional I/O error or contradictory independent base rejects. Synchronize main before retiring and synchronizing the sole marker. Empty WAL continues to require the ordinary strict anchor pair. |

Two destroyed anchors cannot be reconstructed from WAL alone. A stable
pair with one damaged anchor and no complete WAL also fails admission in
this profile. Validating the selected boundary and the full WAL does not
load the transitive catalog or all unframed data at open. Lazy reads validate
the descendants they use. Page checksum and reachability errors remain
distinct from the deterministic old/target outcomes of a valid interruption.
The native Darwin file synchronization path requests `F_FULLFSYNC`.
Process interruption and returned-error witnesses cover the tested
boundaries. Power-loss and storage-device persistence require separate
qualification. [Native I/O admission](models/native-io-admission.md)

An existing WAL obtains a nonblocking exclusive handle lock before inspection.
An admitted equal-anchor main with absent WAL permits a writable owner to
create and lock it exclusively,
synchronizes the file and its parent directory, and binds that handle before
allowing any commit to arm. If an earlier open left an empty name, verify the
same binding and synchronize its directory entry before arming. A failure
denies writable admission and leaves main unchanged. Keep this WAL name and
both native locks throughout the owner lifetime. Ordinary retirement truncates
it to zero and synchronizes it under the existing handle. [ADR 0027](../adr/0027-exclusive-wal-handles.md)

Keep the main file and its WAL together when copying or moving a closed
database with an alternating pair, including its zero-length sidecar.

For an already existing empty WAL and an admitted stable main,
[ADR 0071](../adr/0071-v3-defer-empty-wal-sync.md) settles the namespace
synchronization at open and defers the exact handle's empty-file
synchronization to the first otherwise-admitted write, before arming.
A failure at that boundary is definite and the healthy owner can retry.

## File admission and verification

The v3 owner accepts the v3 envelope and its supported page codecs. A
new file starts at generation zero with two valid anchors. Stage and
synchronize the empty image, then install it at a new name with a
same-directory no-replace operation and synchronize its parent. The
destination WAL is created or opened under ordinary v3 admission. An
ambiguous installation outcome requires inspecting the destination before
retry. An earlier envelope is rejected before accessing its WAL.
[SQL file admission](models/v3-sql-file-admission.md) defines this boundary.

Native verification includes V3 codec goldens, malformed headers and roots,
foreign identity and stale incarnations, frame ordering and target extent
coverage, pre-footer abort, torn apply, anchor and WAL sync cuts and exact
idempotent replay. The batched apply tests also exercise gaps between
destinations, partial writes inside a run and rejection after an already
checked prefix. Use the separate reader, epoch, reclamation and SQL fixtures
for their page and scratch bounds. [Storage tests](../../tests/paged_storage_tests.cpp) ·
[Foundation tests](../../tests/foundation_tests.cpp) ·
[Public file SQL tests](../../tests/v3_public_database_tests.cpp)
