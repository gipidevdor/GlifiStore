# GlifiStore incremental snapshot container v2

Status: implemented experimental wire contract, with bounded local evidence.
[ADR 0008](../adr/0008-incremental-page-wal.md),
[ADR 0012](../adr/0012-current-snapshot-format-only.md),
[ADR 0025](../adr/0025-v2-wal-namespace-admission.md),
[ADR 0027](../adr/0027-exclusive-wal-handles.md) and the
[operational model](models/incremental-page-wal.md) define the ordering,
states and error outcomes. This is an experimental container, not the final HTAP
layout or a qualified durability claim. The catalog payload codec is separately
versioned. The bounded [paged catalog](models/multipage-paged-commits.md) uses the
v2 complete and same-extent commit paths. File names are `database.gsdb` and
`database.gsdb.wal`. [ADR 0034](../adr/0034-sql-temporal-decimal-types.md)
defines the additive temporal and exact numeric catalog encodings.
[ADR 0035](../adr/0035-sql-time-and-interval-encodings.md) extends them with
clock time, normalized fixed offsets and both interval families.
[ADR 0036](../adr/0036-temporal-column-modifiers.md) defines the temporal
precision and interval qualifier attributes.
[ADR 0042](../adr/0042-default-v2-catalog-capacity.md) raises the default
logical image bound within the existing page and WAL layouts.

The [original v2 campaign](../../engineering/evidence/page-wal-v2-local-2026-11-29/README.md)
retains source `54b5bbdc78adc8ba04bdbf7135ca17991240a1f7`, tests and declared limits.
The [current admission campaign](../../engineering/evidence/current-wal-only-local-2026-11-29/README.md)
covers the change in ADR 0012.
The first complete product targets [v3](storage-v3.md). V2 remains the executable
baseline and the input protocol for the proposed offline importer.
**[I]** describes the implemented codec/protocol; **[P]** universal refinement and
physical durability qualification remain open.

## Encoding and bounds

All integer fields below are unsigned little-endian. No C++ object layout is
persisted. CRC32C uses reflected Castagnoli polynomial `0x82f63b78`, initial state
and final XOR `0xffffffff`; `123456789` gives `0xe3069283`. A checksum's own
four-byte field is zero while calculating it. Reserved bytes must be zero.

`B=16384`, fixed data address `A=32768`, maximum logical payload `Lmax=335544320`
bytes (320 MiB) and maximum logical page count `20480`. `P(L)=ceil(L/B)`, with `P(0)=0`.
Main extent admission is between `32768` and `1073741824` bytes;
normal v2 writes need at most `335577088` bytes. Stable checkpoints are page
aligned, but an interrupted extending frame can leave an unaligned extent that
a complete WAL repairs; do not reject that extent before WAL classification.
Its high-water tail may exceed the selected logical extent after shrink and is ignored. It
never grows by appending another complete historical snapshot. Every calculation
is checked before conversion, allocation or I/O.

Existing main admission requires an in-bounds physical extent and at least one
valid v2 root. An existing main outside those bounds or without a valid v2 root
returns `corruption` before reaching the WAL. This preserves main and existing WAL
bytes and leaves a missing WAL absent. Only a newly created main is initialized.
Opening the sidecar binds its parent directory before any replay writes or a
usable owner is returned on a backend with the directory synchronization
capability. This also covers a sidecar left present by an earlier failed open.

## Main file

Superblocks occupy offsets `0` and `16384`; each has the following representation.

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 8 | ASCII `GLIFR002` |
| 8 | 4 | Container version, 2 |
| 12 | 4 | Page bytes, 16384 |
| 16 | 8 | Committed generation |
| 24 | 8 | Fixed payload address, 32768, including generation zero |
| 32 | 8 | Logical payload length, at most 335544320 |
| 40 | 4 | CRC32C of exactly the logical payload bytes |
| 44 | 4 | CRC32C of all 16384 superblock bytes |
| 48 | 8 | Database identity, low word |
| 56 | 8 | Database identity, high word |
| 64 | 16320 | Reserved, zero |

The identity is a nonzero 128-bit binding token, not authentication. Generation
zero requires zero logical length and zero payload CRC. A subsequent generation
may also have an empty payload. Zero-based logical page `p` is stored at `32768+p*16384`.
The last logical page's bytes after the logical length must be zero; complete
retained pages beyond the logical page count are uninterpreted.

When both root metadata validate, identities agree; equal generations must name
identical descriptors. Select the highest valid generation; do not fall back to
an older root if the selected payload is corrupt. One invalid slot may be tolerated.
Classify WAL before validating the selected payload's actual extent and checksum:
in-place replay can have replaced data described by the previous root.

## WAL header

An empty WAL means no pending transaction. A nonempty complete WAL contains a
128-byte header, `frame_count` fixed-size 16400-byte frames and one 32-byte footer.

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 8 | ASCII `GLIFW002` |
| 8 | 4 | Container version, 2 |
| 12 | 4 | Page bytes, 16384 |
| 16 | 8 | Base generation |
| 24 | 8 | Target generation, exactly base + 1 without overflow |
| 32 | 8 | Base logical payload length |
| 40 | 8 | Target logical payload length |
| 48 | 4 | Base logical payload CRC32C |
| 52 | 4 | Target logical payload CRC32C |
| 56 | 8 | Frame count, between 0 and `P(target_length)`, at most 20480 |
| 64 | 8 | Database identity, low word |
| 72 | 8 | Database identity, high word |
| 80 | 4 | Whole-header CRC32C |
| 84 | 44 | Reserved, zero |

Base and target lengths follow the main bounds; a generation-zero base has zero
length and CRC. The identity matches main. The selected main descriptor must
exactly match either base or target generation, length and logical payload CRC.
Older, skipped or divergent complete transactions reject.

## Page frames and commit footer

Frame `i` starts at `128+i*16400` and contains:

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 8 | Logical page ID |
| 8 | 4 | CRC32C of all 16400 frame bytes |
| 12 | 4 | Reserved, zero |
| 16 | 16384 | Complete after-image |

Page IDs are strictly increasing and less than `P(target_length)`. Every page
`p >= P(base_length)` that is logical in the target must have a frame, including
all-zero new pages. Existing pages with unchanged full canonical content need no
frame. Commit emits existing-page images only for changed canonical content;
recovery does not require a minimal image set against potentially already
applied main bytes. Images for the last partial logical page contain zero padding. Page CRC
binds the page ID and image together. The complete target payload CRC additionally
checks the reconstructed combination of unchanged main pages and after-images.

The footer begins at `128+frame_count*16400`:

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 8 | ASCII `GLIFC002` |
| 8 | 8 | Target generation, equal to header |
| 16 | 8 | Frame count, equal to header |
| 24 | 4 | Header checksum, equal to stored header field at offset 80 |
| 28 | 4 | Whole-footer CRC32C |

The total complete WAL length is exactly `160+frame_count*16400`, at most
`335872160` bytes. No trailing bytes are allowed. A WAL shorter than 128 bytes,
or an admitted header whose declared frame/footer extent is incomplete, is
uncommitted. A complete header on an incomplete WAL must bind the selected
checkpoint exactly to its base descriptor. A complete invalid header, frame, footer, binding or
reconstructed target fails closed and is retained. A complete footer binds the
checksummed header; each checksummed frame binds its page and image. These checks
detect accidental damage and do not authenticate adversarial alterations.

## Cached page access and same-extent commit

A serialized SnapshotFile owner can report the cached generation and payload
length, then copy a single logical page for that generation. The returned
full image has canonical final padding. A same-extent update submits a
nonempty sorted list of complete after-images and the next generation.
Admission checks the entire list before arm. The writer emits frames only
for images whose logical bytes differ and advances the target CRC using those
differences. The existing WAL sequence and root representation apply. The
cached snapshot remains complete, and reopening still validates the complete
payload. [Page batch contract](models/same-extent-page-commit.md)

## Commit and recovery ordering

Prepare the owned target payload and changed-page list before setting poison.
Set poison before the first WAL mutation. Truncate WAL, write header, frames and
footer, and sync WAL. Apply framed pages in main and write the first target
superblock, then sync their main file. Select slot `target_generation % 2` when
both roots match the selected descriptor. Otherwise write its peer first and
preserve the sole matching root until that shared sync succeeds. Write and
sync the remaining target root, then empty and sync WAL. Publish the cached
payload and return success after those operations. [ADR 0017](../adr/0017-v2-main-sync-coalescing.md)
No main truncation is performed on shrink. New full-page writes extend main as
needed within bounds. Any post-arm returned failure is `indeterminate`; the
handle rejects reads and retries until reopen. Pre-arm admission failures leave
the healthy snapshot and bytes unchanged.

On open, validate root metadata and classify the WAL before payload checks. With
empty/incomplete WAL, validate the selected payload and padding before retiring
incomplete WAL. For a complete WAL, first validate all header/frame/footer bytes
and generation/identity rules. Privately assemble exactly the target payload by
reading only unframed target portions of main and overlaying framed images.
Every required new page must be framed; missing unchanged bytes are corruption.
The predicted extent after replay must be page aligned; an unaligned tail beyond
all framed page ends is unrepaired corruption and rejects before mutation.
Validate full target CRC and canonical padding, then sync the complete WAL
before writing main. Apply all frames idempotently and follow the same
main/root/WAL retirement ordering. Reopening an already applied transaction
repeats target safely.

Two destroyed root metadata slots are not recovered from WAL alone. Arbitrary
corruption may return `corruption` rather than old/new state. Native process-exit
and prefix-error tests do not model loss of kernel/device caches, every syscall
failure, or physical power loss. Complete catalog encoding/comparison/checksum
CPU work remains proportional to the payload; variable-width changes can affect
many pages. This container does not itself add a page allocator, disk MVCC,
indexing, checkpoint reclamation, or SQL pager integration.

## Bounded verification

The [operational model](models/incremental-page-wal.md#refinement-and-verification)
maps the independent byte fixtures, 702 returned-error/process-exit cases and
request-byte witnesses to this layout. There are 392 returned-error cases and
310 process cuts; 328 sampled-prefix cases are included in the total. Fixed-size
raw updates at 64 KiB, 1 MiB and 4 MiB request one main data page and one WAL
frame; the recorded fixed-width SQL update with 4 MiB of text requests two.
All selected updates have zero main-file growth. These are logical VFS request
bytes rather than physical write-amplification or constant-CPU claims.

The retained campaign also reports 26 passing ASan/UBSan tests, the installed
consumer, 16 analyzer checks, five TSan cases and 19 generated coverage reports.
Full-file corruption fuzzing follows its separate bounded model and evidence
result. **[P]** Exhaustive corruption, all native syscall/error schedules,
volatile/durable device modeling, hardware power loss and a formal refinement
proof are not established by these results.
