# GlifiStore paged container v3

- Status [P] selected target wire and durability contract
- Requirement GFS-FINAL-PAGED-HTAP-001
- Decision [ADR 0024](../adr/0024-final-paged-htap.md)
- Operational model [final paged HTAP](models/final-paged-htap.md)
- Predecessor [snapshot container v2](storage-v2.md)

The main file and one redo WAL form the durable database. Both paths follow
the existing single-owner platform contract. The outer format describes page
addressing, the committed root reference, and redo ordering. The RootSet page
binds the catalog root, reusable and retired extent ledger roots, and up to
256 ordered allocator credit IDs in one committed generation. Page and tree
codecs define the contents of the reachable objects. This is the proposed
final paged format. Existing SQL files continue to use the v2 container until
the v3 reader, writer, recovery and migration gates pass. The internal
[v3 file foundation](models/v3-file-foundation.md) implements the canonical
envelopes and append-only write and replay. The
[durable reserve profile](models/v3-durable-reserved-credits.md) admits
noncontiguous reuse of explicitly reserved addresses without changing those
envelopes.

## Encoding and address admission

All integers are unsigned little-endian fields. Each record is encoded by
field width, independent of C++ object layout. CRC32C uses the
[v2 convention](storage-v2.md#encoding-and-bounds). When computing a CRC
for a record, its own checksum field is zero. The stored CRC fields of nested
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

Two identical full-size anchors in a clean checkpoint occupy offsets 0
and 16384. Each anchor has the following representation.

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
| 68 | 16316 | Reserved zero |

At generation zero, `H` is zero and the RootSet reference is null. At every
positive generation the root reference is nonnull and its birth equals the
committed generation. A root descriptor in the WAL carries the same generation,
high-water and RootSet coordinates, with the database identity in the shared
WAL header. At generation zero there is no RootSet page to read. For a
positive generation, validate the RootSet and each nonnull catalog, reusable
or retirement root page named directly in it. This root boundary uses at most
four data pages, apart from the two anchors and any necessary WAL replay.
Deeper validation follows the [operational model](models/final-paged-htap.md).
An invalid page or graph edge returns `corruption`. The selected generation
remains the authority for acknowledged SQL state. Full graph verification
is an explicit scrub operation.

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

## WAL wire records

The WAL is empty or holds one pending transaction. A complete transaction
has a 128-byte header, the ordered distinct frames, and a 32-byte footer.
The complete byte length is `160 + frame_count * (24 + B)`.
`frame_count` is positive and at most the target high-water mark. Check all
arithmetic in the signed file-offset domain and the configured WAL byte
quota before admission. The host API and storage quota may impose further
limits. If an admitted existing header requires more than the current recovery
quota, open returns `limit` before further WAL validation and preserves both
files. The caller may retry open with sufficient resources. Reopening can stream validation and
replay through bounded buffers and an externally staged frame index. Scratch
storage supplies staging only, with no authority on crash or reopen.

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
| 108 | 20 | Reserved zero |

Frame `i` starts at `128 + i * (24 + B)`. Its first 24 bytes encode the
following fields immediately before the full after-image.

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
has a full frame, including canonical Reserve pages for unused tail credits.
The target RootSet has a fresh frame and its identity, ID, role and birth
agree with the target anchor. Framing a reused ID requires the same
allocation proof as the commit path. A generation can leave other admitted
pages unframed and reference them by their committed incarnation.

| Footer offset | Bytes | Field |
| --- | ---: | --- |
| 0 | 8 | ASCII `GLIFEND3` |
| 8 | 8 | Target generation |
| 16 | 8 | Frame count |
| 24 | 4 | CRC32C of the exact stored header and ordered stored frame bytes, excluding footer |
| 28 | 4 | Whole-footer CRC32C |

The stored footer values must agree with the admitted header. After-image
CRC, frame CRC and the ordered CRC have separate domains. The ordered CRC
detects accidental omissions, substitutions or reordering across the
transaction. The file contains exactly the declared records.

## Publication and WAL classification

The existing serialized commit authority prepares all after-images, allocation
evidence and target RootSet before arm. Validate target bounds, frames and
resources independently of the native write result. Before arm a rejection
preserves the acknowledged state and durable files. Once armed the owner
poisons on a returned write or sync failure and reports `indeterminate`.
Ordinary calls require a successful reopen before retry.

1. Truncate the WAL, write the header, frames and footer, then synchronize it.
2. Apply the complete page after-images to main. Write the first target
   anchor and synchronize the main file. Choose slot `target_generation % 2`
   when both anchors match the base. During replay preserve a sole matching
   anchor until the peer has been written and synchronized.
3. Write and synchronize the other target anchor. After both durable anchors
   agree, truncate and synchronize the WAL. Publish the acknowledged target
   to readers only after these operations succeed.

Read both anchors, classify the WAL, and apply these guards in order. An
invalid complete log or inconsistent anchor pair returns `corruption` and
retains the files. A native admission or transfer failure returns the
existing typed outcome for the stage.

| WAL state | Guards and outcome |
| --- | --- |
| Empty or absent | Require two equal valid anchors, exact stable main extent and a valid selected RootSet boundary. Open that generation. A writable owner binds the empty WAL before accepting a commit. |
| Incomplete | A short header or a valid header with a declared extent larger than the file is uncommitted. Require two equal valid anchors, exact stable main extent and a valid selected RootSet boundary. A complete header must bind to those base anchors. Retire the incomplete log only after this admission. |
| Complete | At least one valid anchor must exactly match the base or target bundle and identity. Every valid anchor must match one of those bundles. Validate the exact WAL extent, all frame and footer bytes, frame legality against the base allocation contract, and the target RootSet boundary through the frame overlay before writing main. The observed main extent must be between base and target ends, and all missing target extension bytes must be covered by frames. Synchronize the complete WAL, replay frames and install both anchors following the publication sequence. Replaying an already applied transaction repeats the exact target safely. |

Two destroyed anchors cannot be reconstructed from WAL alone. A stable
pair with one damaged anchor and no complete WAL also fails admission in
this profile. Validating the selected boundary and the full WAL does not
load the transitive catalog or all unframed data at open. Lazy reads validate
the descendants they use. Page checksum and reachability errors remain
distinct from the deterministic old/target outcomes of a valid interruption.
Native process cuts and injected returned errors require their own campaign.
Physical persistence qualification remains separate.

An existing WAL obtains a nonblocking exclusive handle lock before inspection.
If the WAL is absent, a writable owner creates and locks it exclusively,
synchronizes the file and its parent directory, and binds that handle before
allowing any commit to arm. If an earlier open left an empty name, verify the
same binding and synchronize its directory entry before arming. A failure
denies writable admission and leaves main unchanged. Keep this WAL name and
both native locks throughout the owner lifetime. Ordinary retirement truncates
it to zero and synchronizes it under the existing handle. [ADR 0027](../adr/0027-exclusive-wal-handles.md)

## Compatibility and cutover

The live v3 owner accepts the v3 envelope and its supported page codecs. A
new file starts at generation zero with two valid anchors. Stage and synchronize
the empty image, then install it at a new name with the no-replace and directory
sync rules below. Earlier readers reject v3 by version. Import of v2 catalogs
`GSCAT001`, `GSCAT002` and `GSCAT003` is a versioned migration procedure.

Migration requires exclusive source access. It copies the stable v2 main
and WAL into a private scratch pair within the v2 extents and a configured
scratch budget. Run the v2 reader and recovery on the scratch copy, and
verify the entire logical snapshot before converting it. Source bytes stay
intact. Write a distinct staged v3 main in the destination directory using
the final layout and validate it as an independently complete database.
Synchronize the staged file. The destination namespace is reserved for the
operation, with no existing main or conflicting WAL. Publish the complete
main with a same-directory no-replace installation and synchronize the
destination parent. At publication the destination WAL is absent or empty.
The new owner creates or opens its WAL under normal v3 admission. An error
before publication leaves the source and existing destination names intact.
An ambiguous installation outcome requires inspecting and validating the
destination before retry. Conversion preserves SQL-visible rows, schema,
constraints and requested storage modes. It creates one new file identity.
No automatic format switch or downgrade is part of ordinary open.

Qualification tests include current and legacy codec goldens, malformed
headers and roots, foreign identity and stale incarnations, frame ordering
and target extent coverage, pre-footer abort, torn apply, anchor and WAL
sync cuts, and exact idempotent replay. Scratch budgets and lazy page reads
need their own resource witnesses before the final format is admitted as the
default.
