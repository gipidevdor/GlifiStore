# V3 file foundation profile

- Status [I] implemented internal append-only file profile
- Requirement GFS-V3-FILE-FOUNDATION-001
- Authorities [v3 wire contract](../storage-v3.md), [final operational model](final-paged-htap.md), [ADR 0024](../../adr/0024-final-paged-htap.md), [ADR 0027](../../adr/0027-exclusive-wal-handles.md)
- Local witnesses [v3 file foundation](../../../engineering/evidence/v3-file-foundation-local-2026-11-30/README.md), [native code quality](../../../engineering/evidence/native-code-quality-local-2026-11-30/README.md)

The internal file owner runs the v3 open, read and WAL protocol independently
of SQL. Its first write profile admits sorted contiguous new pages above the
current high water. Old content pages stay immutable.
[Durable reserved-page credits](v3-durable-reserved-credits.md) refine the
empty-credit case to reserve fresh tail pages and consume previously
reserved addresses. The commit and recovery owner rejects active reusable
and retirement roots before writing. Page-role payloads beyond the RootSet
and Reserve witnesses are checked here for envelope, extent, identity and
expected kind. Page content validity belongs to the role codec.

The owners, states and WAL transitions refine the final model. The caller
serializes this file handle and keeps submitted images immutable through a
synchronous commit. There are positive physical byte quotas for main and WAL.
The writer borrows a sorted array of complete after-images and uses fixed
scratch page buffers. Recovery streams the ordered WAL, then reads framed
pages on demand by offset with bounded scratch. Neither path loads an entire
main payload or retains a frame list proportional to WAL length.

The envelope codec, native reads, replay and private mutation planners use
the same constant-time reference and anchor predicates. A nonnull reference
admits a positive page ID and birth within its supplied extent and generation.
A canonical empty anchor has a nonzero file identity, no pages and a null
root. An initialized anchor binds its root to the anchor generation.
Payload traversal excludes the anchor's root-set address where it expects
a content page. The caller still checks its role, edge ordering and snapshot
identity. Fresh tail placement requires an increasing page ID within the
physical extent limit and the already admitted successor generation.
This shared geometry adds no storage or I/O and keeps each caller's guard
order and diagnostics.

## Complete WAL admission and append-only addressing

During complete WAL inspection, record the bounded old-frame and fresh
Reserve addresses described by the [credit model](v3-durable-reserved-credits.md).
The old-frame prefix can contain the single independently authorized
[RootSet retirement](v3-root-set-retirement.md) frame. A transaction using
only the extent tail needs no addresses. Admission verifies every frame and
the footer before checking the immediate roots or authorizing writes.

Strict ordering and complete tail coverage imply that when the frame count
equals the high-water increase, frame ordinal `id - base H - 1` names every
new ID. An immediate target reference in that tail reads the proved ordinal,
checks the entire frame again and validates the requested incarnation. A
reference at or below `base H` reads an unchanged base page. This step needs
one read per referenced page and no per-frame index. The apply pass still
re-reads and verifies each frame before writing it and uses the same synchronization
and anchor ordering. The owner holds exclusive access to the file pair
throughout inspection, overlay reads and apply.

The refinement checks the full ordered footer with a valid but unsupported
Reserve frame, a malformed archive with the same Reserve frame, and a valid
target root placed within the WAL sequence. Witnesses compare main and WAL
bytes with independent fixtures and continue to exercise the native failure
matrix. Runtime bounds follow from the fixed buffers and the number of
checked reads per frame and root reference.

The ordered checksum uses the [incremental storage CRC](storage-foundation.md#incremental-storage-crc-for-ordered-redo)
in both the writer and the scanner. The accumulator consumes the same header
and frame bytes on every target.

### Canonical page assembly

The encoder admits the caller's payload extent and page descriptor before
assembling a private image. It zero-initializes the successful result in
place, fills the header fields and copies the exact payload. The reserved
bytes, checksum field and unused tail remain zero while the image is sealed.
Anchor encoding uses the same ownership pattern for its fixed fields. An
invalid descriptor or excess payload rejects with the existing error and no
image. Empty, partial and full payloads preserve canonical bytes, checksum
coverage and I/O order.

For `B` page bytes and `P` admitted payload bytes, assembly initializes `B`
bytes, writes the fixed fields and copies `P` bytes before hashing `B` bytes.
The encoding source owns one result image and needs no separate full-sized
scratch image or conversion from a raw image to a result after sealing.
Named return value optimization avoids a result transfer on the admitted
native toolchain. There is no I/O or retained staging across calls.

### Bounded inspection transfers

The [ordered frame cursor](storage-foundation.md#ordered-wal-frame-inspection)
borrows four wire frames of scratch, at most 65,632 bytes for this format.
The paged inspection strategy carries the covered extent, last ID,
role flags and ordered checksum across groups. After successful inspection
the owner checks the footer. On rejection it returns before footer checks,
application or retirement. Boundary checks, the apply pass and
synchronization retain their prescribed transitions. The owner continues
to hold exclusive access throughout.

Compare streamed outcomes with independent fixtures across a full group
and short tail. Check duplicate and damaged frames after the first group
and preserve main and WAL bytes on rejection. Native read-fault probes
must exercise both failed-group outcomes. Matched native measurements
distinguish a late rejection from replay through synchronization.

### Root boundary from an admitted page

The boundary reader uses one private page image. For each checked read
strategy, success fills that image and returns the header validated on
those exact bytes. Use that result immediately, before the next read can
reuse the storage. The typed RootSet decoder checks envelope role,
reference, identity and payload range, then decodes and validates the
body against the anchor. It can reuse the reader's checksum and canonical
padding checks because the image and the checked header refer to the
same immutable bytes throughout this step. Standalone decoding of raw
bytes still validates the complete envelope before the typed checks.

The base file reader, complete WAL overlay and staged commit reader
all establish the same header/image association. A failed transfer or
envelope check precedes the typed check. A rejected RootSet stops before
any child-role read. The boundary retains its I/O sequence and checks
one fewer full-page checksum and padding scan for every admitted RootSet.
The [wire witness](../../../tests/paged_wire_tests.cpp) compares checked
and raw decoding with valid bytes and with a separately checksummed
malformed body.

## Frame preparation and ownership

Before arm, decode and validate each immutable submitted image in one scan. Check
its contiguous ordinal, birth and identity against the admitted target.
Check the target boundary through validated reads and admit the WAL extent
before writing. These guards establish the exact frame count and each
after-image's prefix reference.
After arm, assemble each complete frame from that image and proved reference,
compute its unchanged per-frame CRC, and feed the assembled bytes to the
ordered CRC immediately before writing. Compute the footer from that state
after the last frame. No image or frame list is retained. The independent
checked frame encoder and decoder retain malformed-image validation for
callers without preparation proof. The installation pass still reads and
validates the synchronized WAL from its file. Fault witnesses compare exact
main/WAL bytes before and after every interrupted phase.

| Event | Guard and outcome |
| --- | --- |
| Create | Reserve a new main and WAL namespace. Stage two valid empty anchors in an exclusively owned file in the same directory. The bounded staging basename derives from the database identity, so the final basename can use the space available for main and WAL. Synchronize the stage and install the new main by a no-replace operation while retaining its inode lock. Synchronize the directory and bind the empty WAL. A failure after installation is `indeterminate`; inspect the target before retry. Cleanup removes only staging names owned by the operation. |
| Open | Open an existing main without creation and acquire its nonblocking exclusive lock. Decode both anchors and claim the existing WAL handle before inspecting it. A missing WAL is created and claimed during binding only for an admitted equal pair. An admitted clean or incomplete WAL requires the equal or exactly related anchor pair described by [alternating durable anchors](v3-alternating-durable-anchors.md) and validation of the selected root boundary. An admitted complete WAL requires an exact base or target anchor, any additional peer admitted by that model, and valid base and target boundaries before replay. Validate ordered tail coverage and reserve credit authorization before any apply. |
| Read page | Require a healthy owner, in-generation bounds and a checked requested kind, identity and incarnation. Read one page into private scratch and copy to the caller only after successful validation. |
| Commit | Require healthy ownership, exact successor descriptor and contiguous target images for the extension. Validate each complete page and the target boundary against a read-through overlay. Arm only after these checks and byte-quota admission. Use the WAL sync, apply, anchor installation qualified by the successor mode, and WAL-retirement sequence. |
| Retained installed redo | For an admitted small alternating successor, append to the bounded installed prefix, synchronize the complete record, install and synchronize the main target and publish. Explicit checkpoint or capacity pressure retires the installed prefix under the same owner. Retry an unsettled retirement before any later arm. See [retained redo](v3-retained-redo-prefix.md). |
| Deferred installed retirement | In the optional profile, a fallback transport that completes all prescribed main barriers may publish its checked target with one fully installed record retained. Explicit checkpoint or the next arm synchronizes its retirement; failure retains the retry obligation. See [installed redo retirement](v3-installed-redo-retirement.md). |
| Deferred home redo | For an admitted strictly fresh successor, synchronize its complete record and transfer all home pages before publication. Keep the original stable base until checkpoint; recovery checks and applies every complete record. An incompatible publication, capacity pressure or explicit checkpoint synchronizes the latest home boundary and retires the prefix before any later arm. See [deferred home checkpoints](v3-deferred-home-checkpoint.md). |
| Returned armed error | Preserve the pair for reopen and poison the old owner. New reads and commits return `indeterminate` until reconciliation by a new owner. |

The Darwin backend provides no-replace installation and directory sync. The
first writable profile checks both capabilities before using them. Native tests establish software-fault outcomes and leave physical
persistence qualification open. SQL uses this owner through the
[public V3 publication contract](v3-public-sql-publication.md).

Sidecar contention returns `busy` before WAL inspection or mutation. A
failed v3 create after main installation keeps the existing `indeterminate`
outcome. Retain both native claims until the admitted owner closes.

## Existing empty WAL read admission

[ADR 0071](../../adr/0071-v3-defer-empty-wal-sync.md) distinguishes a checked
read owner of an existing empty sidecar from its first write admission.
The acquired main and WAL descriptors stay exclusively locked throughout
their owner lifetime. The native directory synchronization still settles
at open, while the actual empty WAL descriptor's file synchronization may
remain pending. There is no deferred pathname resolution. The pending
state is a private boolean of the serialized file writer and grants
neither page allocation nor content authority.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Opening, existing WAL inspected as empty and admitted anchor pair | Validate exact main extent, selected RootSet and boundary, Reserve credits and predecessor, including the alternating mode's exact peer witness when anchors differ. Synchronize the sidecar's containing directory. | Return the ordinary checked root and existing locked WAL descriptor with a pending empty-file synchronization obligation, or the reached open failure. |
| Pending, read or close | Use the original admitted read, pin and snapshot transitions. Close releases the native locks. | No new durable state or log bytes. |
| Pending, first commit has passed the original pre-arm extent, images, allocation, root transition and participant admission | With writer serialization and exclusive file gate retained, synchronize the exact locked empty WAL descriptor. | Success clears the pending obligation before arm. Failure returns its definite I/O or allocation outcome without poisoning the owner, writing the WAL or exposing a successor. Retry can settle the same obligation. |
| Synchronized or ordinary writable owner | Apply the commit sequence and the four mirrored or three alternating armed synchronization barriers. | Same acknowledged generation, ordered WAL, poisoned failure and recovery authority. |
| Opening with missing or newly created WAL, incomplete WAL, or complete WAL | Retain the original directory/file synchronization and clear or redo sequence. | No pending empty-file obligation in these cases. |

The empty observed WAL has no redo authority. The selected main still
has its checked anchor pair and its complete unchanged graph boundary.
A read-only process performs no home or log mutation. A crash while
its empty-file synchronization is pending therefore cannot produce an
unacknowledged new target through this owner. An earlier unretired WAL
from an interrupted previous owner may reappear after power loss. The
ordinary checked anchor and complete/incomplete redo admission retains
its previous authority. The pending synchronization is mandatory before
the next owner writes any WAL byte, ruling out mixing a new partial log
with a prior unsynchronized empty-file retirement. A crash after
synchronization and before arm sees the same empty WAL and unchanged
selected main as the original writable admission. A crash or I/O error
after arm uses the original commit and replay rules.

The first write synchronizes only after the existing pre-arm checks and
any private successor epoch registration. On failure that private epoch
has no publication authority and its released weak registry entry
remains eligible for ordinary reclamation. No read can observe a
transient poison, retired-page claim or provisional target. Successful
commits clear the obligation once per owner, independent of transaction
count. Native fault tests must distinguish the deferred pre-arm file
sync from the armed WAL synchronization after frame writes, including
failure before and after the sync call, exact empty WAL and prior main,
retained old-page and root pins, rejection before sync, retry, later
commit, directory failure, missing/incomplete WAL and complete redo.
Read-only and reopen performance observations retain the same checked
boundary and separately account for the first admitted write.

## Disjoint creation names [I]

Before the first staging open, choose the bounded identity-derived stage
in the main file's directory. If the requested basename has the same
two decimal identity components as a suffix, append a fixed nonnumeric
stage suffix. This guard covers the literal stage basename and its
case-insensitive spelling. The ordinary candidate ends in the identity
digits, the alternate ends in a fixed alphabetic suffix, and neither
can coincide with the appended WAL name. The caller retains the ordinary
stable-directory ownership obligation. No implicit renaming of a foreign
entry, fallback on an occupied stage or retry search is admitted.

The public main name must stay absent through both private anchor writes
and synchronization. A collision-free no-replace installation is the
first exposure. A definite first-write failure can discard only the private
stage. Check the stage-shaped main as an ordinary create, independent reopen
and injected pre-publication rejection. Name selection costs O(path bytes)
work and temporary path storage, constant additional basename bytes and zero
additional file operations. Root encoding, WAL authority, cleanup ownership
and the post-install indeterminate boundary are unchanged.

## Allocation failure reporting [I]

Diagnostic text is optional. Before create installs the main name, before open
arms complete-WAL recovery, and before commit arms the WAL, a standard allocation
failure returns `limit`. Explicit owner-admission and commit preflight guards
using `page_error` retain their selected error code when diagnostic space is
unavailable. Allocation failure while assembling a nested validation error
follows the phase's allocation-failure outcome. These paths publish no new
generation. Clean and incomplete-WAL open still binds the sidecar for the same
selected generation.

After create installs the main name, or after open or commit arms WAL mutation,
allocation failure returns `indeterminate`. A failed factory returns no file
owner. Create cleanup is limited to its staging name. A failed armed commit
leaves the live owner poisoned and preserves issued immutable pins. Anchor,
root, read, pin, and commit rejections from a poisoned owner keep their
`indeterminate` code even if diagnostic text cannot be allocated.

The allocation handlers must construct the selected error with an empty message
without requiring heap storage. Native failure witnesses must check the error
and the resulting namespace or owner state before reopening. This refinement
uses the existing install/arm guards and introduces no retained memory, retry,
publication event, or durability assumption.
