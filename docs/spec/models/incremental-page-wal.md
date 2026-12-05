# Incremental fixed-page redo WAL model

- Status: implemented; original v2 protocol exercised by a bounded local macOS campaign
- Requirements: GFS-PAGE-WAL-001, GFS-STORAGE-001, GFS-MACOS-001, GFS-CPP-POLICY-001
- Decisions: [ADR 0008](../../adr/0008-incremental-page-wal.md),
  [ADR 0012](../../adr/0012-current-snapshot-format-only.md),
  [ADR 0014](../../adr/0014-owned-snapshot-input.md),
  [ADR 0016](../../adr/0016-fixed-width-v2-point-update.md),
  [ADR 0017](../../adr/0017-v2-main-sync-coalescing.md),
  [ADR 0025](../../adr/0025-v2-wal-namespace-admission.md),
  [ADR 0027](../../adr/0027-exclusive-wal-handles.md),
  [ADR 0028](../../adr/0028-v2-incomplete-wal-binding.md)
- Representation: [container v2](../storage-v2.md)
- Composition: [operational models](../operational-model-v1.md),
  [native VFS](storage-foundation.md#native-file-and-vfs),
  [fault observation](../snapshot-fault-model-v1.md),
  [engine publication](engine-concurrency.md)
- Historical verification source: `54b5bbdc78adc8ba04bdbf7135ca17991240a1f7`
- Historical evidence: [page-WAL v2 local campaign](../../../engineering/evidence/page-wal-v2-local-2026-11-29/README.md)
- Admission evidence: [current format regressions](../../../engineering/evidence/current-wal-only-local-2026-11-29/README.md)

Use `M=(Q,D,Sigma,->,Q0,Inv,Out)` as defined by the operational-model contract.
The protocol descriptions are **[I]**, implementation-derived from
`src/storage/snapshot_file.cpp` and the declared native VFS contract. The
current model includes the admission amendment in ADR 0012. Bounded observations
from the historical campaign below apply to its immutable source. Universal
initialization, preservation and refinement obligations remain **[P]**.

## Owners, modes and initial predicate

`Q={unopened,classifying,reconstructing,syncing_replay_wal,replaying,healthy,
prepared,wal_armed,wal_committed,applying,publishing,first_root_sync,
peer_root_sync,retiring,poisoned,rejected,destroyed}`.
`Q0={unopened}`. `D` contains the uniquely owned main/WAL native handles, file
identity, valid root descriptors, cached immutable payload and generation,
prepared next payload, ordered changed-page images, native effects, and health.
`Sigma` contains open/read/commit/close, successful or failed native operations,
resource admission failures and interruption events. `Out` contains `Result<T>`
success, known rejection, `indeterminate`, factory failure and process exit.

Modes are `native_v2` and isolated `fault_observed_v2`; they share the wire
protocol. Native backend selection and synchronization primitives are orthogonal
platform contracts. No live mode change is admitted. A caller serializes raw
`SnapshotFile` methods. The SQL engine retains its commit mutex, immutable RAM
catalog owners and sole transactional authority; SQL readers do not borrow disk
page addresses. This model admits no external replacement or mutation of live
main/WAL files.

### Commit input ownership and page images [I]

Borrowed and owned input are per-call preparation modes. Both require one live,
serialized `SnapshotFile` owner. For the borrowed call the input span remains
live and immutable throughout the call. In the owned call an exclusive caller
snapshot provides the generation and payload vector. The caller keeps the
snapshot live and grants its payload storage to the file on successful return.
The SQL commit authority uses owned input after encoding and prepares catalog
publication before calling storage.

| Transition | Guard, effects and outcome |
| --- | --- |
| healthy -> healthy | A payload over the bound or a generation other than the nonwrapping successor returns the existing known error before allocating or arming the WAL. Both input modes preserve the cached snapshot and files. |
| healthy -> prepared | Admit generation and size. An extent-changing borrowed input creates a private payload copy. Same-extent borrowed input uses the caller's immutable span directly. Owned input uses the caller's vector as the stable image source. Prepare ordered page IDs, the target descriptor and WAL metadata before arming. A preparation allocation failure returns `limit` and leaves the owned input intact. |
| prepared -> wal_armed -> wal_committed -> applying -> publishing -> retiring | Both input modes follow the same WAL and main transitions below. On a returned post-arm failure the file is poisoned and the caller's owned input remains intact. |
| retiring -> healthy | After successful WAL retirement, adopt the prepared vector or overwrite the changed logical bytes in the admitted same-extent cache. Acknowledge the commit after this nonallocating handoff. Owned input's vector remains valid in its moved-from state. |
| poisoned -> poisoned | Both commit calls return `indeterminate` before input preparation and preserve the caller's owned input. |

For a page present in both generations, compare the shared logical prefix and
require any excess logical bytes of either generation to be zero. This is
equivalent to comparing the full zero-padded images. A page newly logical in
the target is always framed. Main publication borrows a full logical image
directly and builds one zero-padded buffer for a partial image. Each native
page write receives exactly `B` bytes at its existing offset. Every borrowed
page view expires before the next transition that can move its vector.

Refinement requires equality of page IDs, frame bytes, checksums and the native
write/sync trace for equal inputs across both entry points and across the page
comparison implementations. Errors keep their pre-arm/post-arm boundary. The
owned cache handoff cannot allocate and occurs only after retirement. Verify
partial-page growth/shrink with zero and nonzero excess, newly logical zero
pages, owned input retention after rejected commit, raw and SQL recovery fault
cuts, and reopened generation and payload. The native backend uses the page
view synchronously, while the fault observer records operation metadata.

Eligible full engine commits use [bounded parallel frame preparation](parallel-wal-frame-preparation.md).
The preparation model preserves the same page IDs, frame bytes and checked
native call sequence described here.

For a complete same-extent borrowed commit, the verified cache stays live
and unchanged throughout comparison, CRC preparation, WAL and main writes.
Public reads only return owning copies or copy to caller-supplied pages.
Therefore the borrowed input cannot alias the cache, and its lifetime
extends through this serialized call. After WAL retirement, the cache
already has enough live writable storage for every logical page. Copy only
the slices recorded in the changed page list, clipped to the logical tail.
Equal extent and checked page comparison prove that every omitted page
already matches the successor bytes. No caller buffer is retained. A
post-arm failure retains the old cache behind the existing poison guard.

For a payload of `B` bytes, page size `P` and `D` changed pages, discovery
and checksum preparation retain their original bounds. Additional cache
handoff work is proportional to the logical bytes in the changed pages, at
most `D * P`. The admitted route uses the existing changed-page list and
bounded WAL scratch, with constant extra byte storage. This removes one
`B`-byte private allocation and its input copy. The retained cache extent,
total WAL and main I/O, and number of participants retain their bounds.
Verify both cache owner representations, no-op generation advances, a
first-page edit and a partial last-page edit, rejected calls, returned
failures, extent changes and exact complete reopen. Compare peak RSS and
durable commit time for the same large borrowed payload, including unchanged,
sparse, dense and small or extent-changing control inputs.

### Checkpoint and replay byte initialization

Open prepares one private byte allocation of the already admitted logical
extent. The allocation starts without an initialized payload. Checkpoint
loading writes its entire extent through one exact VFS read. Complete WAL
replay writes each ordered framed page and then the disjoint unframed
ranges. The frame ranges and gaps partition the logical extent, clipping the
last range at the target length. A rejection during either fill destroys
the private owner without reading its unwritten bytes.

| State and event | Guard, transition and outcome |
| --- | --- |
| classifying or reconstructing, extent and allocation admitted | Allocate precisely the logical extent. A zero extent has an empty allocation. Only checked I/O and writes to admitted payload ranges may access it until the fill is complete. |
| classifying, checkpoint read succeeds | Every requested byte is initialized. Check the original checksum and final physical padding in the same order. Adopt the allocation only after the checks pass. |
| reconstructing, last required range is written | The ordered frame and gap coverage witnesses imply complete initialization. Check the original checksum before any replay write. Adopt the allocation only after replay and retirement succeed. |
| healthy, read or commit | Borrow fully initialized cached bytes under the existing exclusive owner. The generation is the healthy root header's generation. Sparse updates retain this owner and write their admitted ranges after retirement. A full commit takes the caller's existing vector after retirement. |
| any allocation or fill failure | Preserve the existing `limit` or checked I/O outcome. Destroy an unpublished allocation without returning a span or a snapshot of its partial contents. |

Both cache owners use linear retained space in logical bytes. Open writes
each logical byte once through its filling ranges and reads it for the
checksum, with no preceding initialization pass. Replay additionally
validates the bounded frame stream and its physical padding as before.
The public owning read still copies the verified bytes. The two factory
callers borrow the verified read-only span synchronously. Allocation,
checksum and I/O order, the first diagnostic and file changes refine the
original checkpoint and replay rules. Verify complete and partial final
pages, empty snapshots, alternating WAL frames and main gaps, rejection
before complete initialization, post-replay cached reads, sparse mutation
and full successor publication using the existing recovery and fault suites.

### Fixed-width patches [I]

Fixed patch input is a third preparation mode for the same serialized owner.
The caller supplies a nonwrapping successor generation and a borrowed span of
one or two eight-byte replacements. Each replacement has a logical payload
offset, eight expected bytes and eight replacement bytes. The input span stays
live and immutable throughout the synchronous call. The payload length stays
constant. Storage treats its contents as opaque bytes.

| Transition | Guard and outcome |
| --- | --- |
| poisoned -> poisoned | Return `indeterminate` before inspecting replacements or issuing I/O. |
| healthy -> healthy | A nonsuccessor returns `conflict`. A zero or excessive count, unordered, overlapping or out-of-bounds ranges return `invalid_argument`. An expected-byte mismatch returns `conflict`. Each rejection preserves the cache, input and both files. |
| healthy -> prepared | Validate every range against the cached payload. Derive sorted distinct affected page IDs and stage canonical page images by copying the touched logical page bytes and applying their replacement portions. Include a page only if at least one byte changes. Derive the same target checksum as whole-payload encoding. At most four staged pages are required. |
| prepared -> wal_armed -> wal_committed -> applying -> publishing -> retiring | Use the common WAL and main transitions below with the staged page source. Retain the existing poison and `indeterminate` rules on post-arm failure. |
| retiring -> healthy | After WAL retirement succeeds, overwrite only the admitted ranges in the cached payload and update the cached generation. These operations do not allocate. |

Let `C` be the Castagnoli CRC with the v2 initial and final conventions,
`A` the linear zero-byte transition and `s` the logical suffix length after a
replacement. For equal-width expected and replacement bytes `u` and `v`, the
CRC difference is `A^s(C(u) xor C(v))`. The affine terms cancel because the
widths match. The suffix's own contents cancel because both payloads share
them. XOR each replacement's shifted difference into the cached full checksum.
Disjoint ranges permit independent contributions. Precomputed powers of `A`
bound the work by the logarithm of the maximum payload length per replacement.

Refinement requires the same main and WAL bytes, checksums, write and sync
sequence, and reopen outcome as the complete-payload commit of the resulting
bytes. Test against independent complete checksum calculation and reproduction
of the target via an owning commit, including no-op bytes, a page straddle,
last-page padding and rejected ranges. The existing complete WAL validation and
replay path applies to images from all three preparation modes.

### Initial catalog decoding [I]

After successful storage open and recovery, the fresh file owner is healthy and
confined to the SQL database factory. A private factory-only read may borrow
the cached snapshot for synchronous decoding. The file owner remains live and
its snapshot stays immutable during the borrow. The resulting catalog owns its
decoded values. The factory ends the borrow before moving the file owner into
the database state or publishing the catalog.

| Transition | Guard, effects and outcome |
| --- | --- |
| healthy -> healthy | A freshly opened file under the unpublished factory owner yields a read-only reference to the cached snapshot. The reference is valid only for local factory decoding before publication. No cached bytes or generation change. |
| healthy -> destroyed | If decoding or the catalog generation check rejects input, the factory returns the existing error. The hidden file owner releases the native lock and no database handle is published. |

Refinement requires the same decoder input bytes, generation checks and
decode errors as the previous factory path. The borrow eliminates the
intermediate payload allocation and its allocation-failure path. The decoded
catalog owns every value independently of the cached snapshot. The public
owning read remains available to raw storage callers.

`Init` requires a fresh, unopened C++ owner and a supplied path. Only a newly
created main may be initialized. Existing main admission uses the v2 size and
root guards, including for an empty file or bytes from another format. Factory
failure returns no owner. Rejection at the existing main admission guard preserves
main and WAL bytes and leaves a previously absent sidecar absent. A failure
during creation or subsequent recovery may leave external effects.

An admitted main file holds a nonblocking exclusive native handle lock.
After opening or creating the WAL, its handle must also obtain that lock
before namespace binding, size inspection, cleanup or recovery. A sidecar
alias to an already owned native file returns `busy` with no new writable
owner. Failed admission releases the provisional main and WAL handles. A
healthy owner retains both locks until destruction. The ordinary directory
and identity guards still govern reopening an unowned WAL.

## Descriptors and bounds

Let `B=16384`, `A=32768`, `Lmax=320 MiB`, `P(L)=ceil(L/B)` with `P(0)=0`.
The [default v2 capacity model](default-v2-capacity.md) establishes the extent.
A descriptor is `H=(identity,generation,length,payload_crc)`; the fixed payload
address is `A`. Generation zero requires zero length and checksum. `0<=length<=Lmax`.
Zero-based logical page `p` starts at `A+p*B`; all arithmetic is checked before
allocation or I/O. Main physical admission is between `A` and 1 GiB; stable
empty/incomplete-WAL checkpoints are page aligned. A partially applied extending
frame can leave an unaligned extent which complete WAL recovery must repair.
Normal v2 writes need at most `A+P(Lmax)*B`. The physical extent may exceed the
selected logical extent after shrink. No main truncation is required.

A WAL transaction is `W=(identity,Hbase,Htarget,F)`, where target generation is
exactly the nonwrapping successor of base generation, and `F` is a sorted unique
list of bounded page IDs and full after-images. All pages in
`[P(base.length),P(target.length))` occur even if zero-filled. Commit-generated
other frames name changed pages only. Recovery accepts a redundant existing-page
image if the complete transaction validates; it cannot generally establish
minimality against old bytes after partial application. Last-page padding is
zero. Header, each bound page/image and
commit footer have independently checked checksums and reserved fields. Exact
declared length is required for a complete transaction; trailing bytes reject.

## Incomplete header admission

An incomplete body following a checked header is classified under the main
and WAL ownership claims. If the header's base descriptor matches the
selected root, validate the selected checkpoint extent, logical checksum and
padding before retiring the incomplete suffix. A mismatch gives `corruption`
and preserves both byte streams. The single-commit model reaches the base
root here because main application follows a complete, synchronized WAL.
A shorter prefix cannot provide a descriptor and retains the existing
checkpoint guard. Complete WAL recovery still accepts either its base or
target when the reconstructed target verifies.

The refinement witness starts with the same database identity across
generations and retains an incomplete WAL whose target is the selected
checkpoint. It also independently changes a same-generation base CRC and
recomputes the header checksum. Both inconsistent pairs must fail before
truncation, while a matching incomplete header and a short prefix retire.

## Contiguous reconstruction reads

In `reconstructing`, validate and overlay the sorted after-images first.
The owner may read up to four contiguous frames per logical VFS transfer.
Each batch is a private fixed buffer of at most 65,600 bytes; its occupied
prefix derives from the admitted remaining frame count. After a successful
batch read, consume its full frames in order using the existing
per-frame checks. Keep the last validated ordinal across batch boundaries.
The candidate retains only the checked logical payload and page ordinals.
The final short batch never includes footer bytes. An empty frame list
performs no frame read. For a failed multi-frame transfer, inspect at most
four single-frame reads in the original order to preserve the first failing
read or malformed-frame outcome. A failed single-frame transfer returns
directly. If all single-frame reads validate after a failed batch, keep the
original native error. Each of these failures discards the private
candidate, including every earlier batch, without applying or retiring the
WAL. No failed batch may proceed to another batch or to WAL synchronization.

The gaps between framed ordinals partition the unchanged target pages. For
each nonempty gap, its exclusive end must fit the base page count and the
observed main extent. Then read its logical bytes directly into its disjoint
range in the private target. If a gap includes a partial final target page,
read and check its zero padding separately. A checkpoint also checks only
its final padding after validating the full logical checksum.

The bounds remain those of the same target and base descriptors. If a read
or padding check fails, discard the private target and retain both files.
The full reconstructed-target checksum and synchronization still precede
any replay write. Each unchanged logical byte is read once, and at most one
padding suffix is read. Each nonempty gap needs one logical transfer in the
VFS; there is no frame bitmap or page-sized copy for that gap. Tests compare
exact visible bytes for separated gaps and a partial final page, and verify
that bad unframed padding fails without touching the WAL or main file.
Refinement also requires exact reconstruction across a full and short batch,
rejection of duplicate ordinals across a batch boundary, and preservation of
both files when a later frame fails after earlier frames were validated.
Native paired observations distinguish sparse and dense replay and record
whether synchronization is in the timed interval. The local read-fault
witness exercises the bounded error-precedence path and clean reopen.
[Reproduction](../../../engineering/evidence/native-audit-cycle-local-2026-11-30/dense-recovery-reproduction.txt)

## Guarded transitions

### Main sync coalescing [I]

[ADR 0017](../../adr/0017-v2-main-sync-coalescing.md) defines a common main
publication transition for commits and recovery. The main owner additionally
records an optional sole matching root slot. When both decoded roots match the
selected descriptor, or both were initialized and synchronized, either can
anchor the next operation. An invalid or older peer leaves only the selected
slot as an anchor. This field is transient and is derived again on every open.

| Transition | Guard, effects and visible outcome |
| --- | --- |
| reconstructing -> syncing_replay_wal -> replaying | A readable complete WAL alone has no successful sync witness after a prior interruption. Validate it and the full reconstructed target before requesting WAL sync, then apply on success. The selected descriptor is its base or target. Preserve a slot matching that descriptor. Sync failure returns no owner before any main mutation. |
| wal_committed/replaying -> first_root_sync | Write changed data pages and the first target root. Choose generation parity when both roots match the selected descriptor. Otherwise choose the peer of its sole matching slot. Retain the complete synchronized WAL. |
| first_root_sync -> peer_root_sync | A successful shared main sync covers the preceding data and first root writes. Write the other root with the target descriptor and request its own main sync. The first target slot remains untouched through this transition. |
| peer_root_sync -> retiring | A successful peer sync lets the owner adopt the target descriptor and clear the sole-slot marker. Retire the WAL with the existing truncate and sync. |
| applying/first_root_sync/peer_root_sync/retiring -> failure | Retain the existing commit poison and indeterminate result. A failed recovery returns no owner. An interruption requires fresh open and classification. |

Before the shared sync, an untouched selected root remains available. An intact
new root may be visible before all changed data. Classification accepts either
descriptor; reconstruction overlays the complete WAL before checking the target
payload. A torn first root rejected by root decoding leaves the selected root
available. On success of the shared sync, the preceding writes are covered by the
existing file-sync assumption, so a torn peer write can leave the first target
root and target data available to replay. No WAL retirement begins until both
root writes and data are covered. These obligations admit a single usable slot
or a distinct older peer at entry and do not establish recovery from independently
damaged anchors or physical power loss.

### Complete lifecycle

After main admission, each new owner enters `BindingWal` before
classification. On a native backend with directory synchronization, opening
an existing sidecar establishes presence only. Its creating attempt may have
returned before the directory request succeeded. A new sidecar is synchronized
through its file handle first. In both cases a successful parent directory
request is required in this owner before classification and before any
replay or retirement writes. A failure returns the native I/O error and no
owner, retaining main bytes and any visible sidecar for a retry to bind.
The complete replay still synchronizes the validated WAL file before its
main writes. Healthy commits retain the already bound pathname and add no
directory requests. The admitted Darwin backend supplies this directory request;
non-Apple implementations are outside the current product scope.

Admission witnesses deny the first sidecar directory request and observe
the created empty entry, then deny the retry against that same name and
verify no file mutation or owner escape. Recovery traces place the directory
request before the complete-WAL synchronization and all replay mutations.
These transitions verify native request ordering and retain the physical
durability qualification boundary.

| Transition | Guard, effects and visible outcome |
| --- | --- |
| unopened -> binding_wal | Open and exclusively lock main. On new main, write both empty v2 roots with synchronization/creation-directory handling. On existing main, validate physical bounds and decode both v2 root slots. Select the highest valid root; two valid roots must agree on identity and equal-generation descriptors. A single valid root admits an invalid peer. The WAL may be opened only after a new main has initialized or an existing main passes admission. |
| unopened -> rejected | Existing main has invalid size, no valid v2 root, or two valid but conflicting roots. Return `corruption` before opening the WAL and preserve both files. Earlier native path, lock, size and read errors retain their visible outcomes. |
| binding_wal -> classifying | Open the sidecar. Synchronize it if newly created. Request parent directory synchronization regardless of whether the name existed. Advance only on success. |
| binding_wal -> rejected | Return the native binding error before recovery writes, without an owner. An empty name created during this open can remain visible. |
| classifying -> healthy | Classify the WAL before checking the selected root's payload. With a complete header and incomplete body, require that its base matches the selected root. With an empty or admitted incomplete WAL, validate selected logical payload extent, complete CRC and final padding; then retire incomplete bytes if needed. Cache this snapshot. |
| classifying -> reconstructing | A complete WAL validates in full and binds the database identity. Selected root exactly matches its base or target descriptor. Do not require the selected old payload CRC or extent before overlay. Allocate bounded target and overlay all validated after-images on unchanged main bytes. |
| reconstructing -> syncing_replay_wal -> replaying | Every required new page is framed, all unframed target bytes exist in main, target final padding is canonical and complete target CRC matches. The predicted extent after all framed writes is page aligned. Sync the complete validated WAL before any main writes. |
| replaying -> publishing -> retiring -> healthy | Apply every framed image idempotently. Write the first target root and sync main together with its changed data. Write and sync its peer, then resize WAL to zero and sync it. Cache the complete target. Repeating open/recovery has the same target outcome. |
| classifying/reconstructing -> rejected | Malformed WAL with a complete invalid header or invalid complete transaction, generation/identity/descriptor disagreement, missing unmodified bytes, bad reconstructed checksum or bounds return an error and no handle. Such invalid WAL is retained; replay main writes require validation. |
| healthy -> prepared | Validate successor generation and payload bounds. Prepare the stable complete payload or stage the affected page images as specified above. Finish changed-page discovery before arming persistence. Frame encoding uses bounded stack buffers. Admission failure returns known rejection and preserves the cached state and file bytes. |
| prepared -> wal_armed | Set poison before the first WAL resize/write. Clearing an old empty WAL is still an externally effective operation. |
| wal_armed -> wal_committed | Write full header, ordered page frames and footer; synchronize WAL successfully. No main page mutation precedes this boundary. |
| wal_committed -> applying -> publishing | Write each frame at its fixed logical address and write the first target root selected by the main-sync rule. Sync main, then write and sync the peer. Retained physical tail is never made logical without a new required frame. |
| publishing -> retiring -> healthy | Empty and sync WAL. Move the prepared complete payload into the cache or overwrite the admitted fixed-width ranges. Publish the cached generation, clear poison and return success. Publication to SQL readers follows the existing prepared immutable-catalog protocol. |
| wal_armed/wal_committed/applying/publishing/retiring -> poisoned | Any returned operation failure or translated allocation failure returns `indeterminate`. Earlier effects may remain; a retry cannot assume rollback. Reads and commits reject until owners close and reopen reconciles. |
| healthy -> healthy | Read returns the cached owned snapshot copy. A failed copy returns admission error without changing health. Generation/admission rejection does not arm the WAL. |
| poisoned -> poisoned | Read/commit return `indeterminate` without attempting fresh persistence. |
| any live state -> destroyed | Owner destruction releases native handles once; best-effort close is not an acknowledged commit or qualified durability event. |

Allocation failure cannot require a second allocation to report the outcome.
If preparation or a checked diagnostic cannot allocate before arming, return
`limit` with an empty message. After arming, retain poison and return
`indeterminate` with an empty message if needed. The same allocation-free
outcome is available at the poisoned read and mutation guards. This contingency
adds constant work and space and issues no further I/O. It preserves the
publication authority's ability to retire the uncertain transaction and poison
the database owner even while diagnostics cannot allocate.

An abrupt process exit is not a returned error. A fresh open classifies the bytes
left by the admitted interruption model; injected observation must be detached
unless recovery itself is the separately enumerated campaign. Native errors may
have prefix effects even when an operation did not return success.

## Safety invariants and observable outcomes

**IPW-1:** only one native owner modifies a main/WAL pair, and only one SQL commit
authority publishes its catalog. Active SQL snapshots retain immutable memory.
**IPW-2:** before complete WAL synchronization, no main data page is modified by
that commit. During commit and recovery application, the synchronized complete
redo transaction is retained.
**IPW-3:** every complete WAL is validated and its reconstructed complete target
CRC/padding checked before the replay WAL sync. Successful sync permits recovery
writes. No unvalidated page ID becomes a native file offset.
**IPW-4:** successful acknowledgement follows all declared WAL/main/root/WAL
retirement sync calls. Under the admitted filesystem model, a subsequent open
returns the target; this does not establish physical power-loss qualification.
**IPW-5:** within the bounded single-commit prefix/process-interruption model, a
successful reopen returns the exact base or exact target snapshot, never mixed
bytes. A complete committed transaction requires target. Arbitrary corruption
can instead cause fail-closed rejection; no general salvage promise is made.
**IPW-6:** newly logical zero pages are explicitly framed; physical tail bytes
are never an implicit source for new payload. Final page padding is canonical.
**IPW-7:** known pre-arm rejection leaves persistent and cached snapshots
unchanged. Post-arm failure is distinguishable and poisons the handle. Recovery
errors return no usable handle; they need not erase prior valid recovery effects.
**IPW-8:** an existing main reaches the WAL only with a valid v2 root inside
the physical size bounds and with agreement between two valid roots. A root
admission rejection preserves main and existing WAL bytes and leaves an absent
WAL absent. Existing bytes cannot trigger fresh initialization.

## Refinement and verification

The representation relation maps main descriptor fields, fixed offsets, framed
images, cached vectors, poison and native-owner lifetime to the data above.
Allocation/byte comparison/codec loops may be internal stuttering, but success,
known rejection, indeterminate outcome, poison and synchronization boundaries
must remain observable in the abstraction. Review initialization, preservation
and representation separately; implementation names and passing tests do not
discharge weak simulation or liveness obligations.

**[I]** `tests/storage_tests.cpp` independently encodes the published v2 layout.
It exercises base/target-root recovery, a partially applied main failing its old
CRC, missing new zero pages, unframed corruption, duplicate/out-of-range IDs,
padding, footer/header binding, exact lengths and unrepairable physical tails.
Complete malformed WAL fixtures compare the resulting files to require byte
preservation. The historical campaign also tested the old classification of a
v1 main. The amended guard requires an invalid-main fixture to preserve an
existing sidecar or leave it absent, a valid v2 root with invalid peer to open
successfully, and an invalid WAL header beside a valid v2 main to reject before
mutation.

`tests/fault_tests.cpp` records and enumerates its bounded commit/recovery traces,
requiring each selected fault to fire, comparing exact generation/payload and
SQL values, checking poison and reopening twice with injection detached. The
retained local result is 702 injected cases: 392 returned errors plus 310 abrupt
process exits. Its 328 sampled-prefix cases are a subset of those 702.
The diagnostic-exhaustion witness cuts allocation before borrowed preparation
and after a successful WAL synchronization for both storage and SQL commits.
It checks the healthy pre-arm result, the poisoned owner under continued
exhaustion and the exact recovery target after reopening.

| Historical successful baseline from the five-sync commit protocol | Logical before/after events |
| --- | ---: |
| Raw 8 KiB to 40 KiB commit | 34 |
| Raw payload to empty commit | 22 |
| SQL UPDATE plus INSERT commit | 26 |
| Complete successor WAL recovery | 20 |
| Same-target WAL recovery | 20 |
| Incomplete WAL retirement | 4 |
| Same-target WAL repairing a framed main byte | 20 |

These are actual recorded logical VFS events, not native syscall or sector counts.
The same campaign includes the following successful request-byte witnesses;
setup writes are excluded and complete payload/SQL values are checked on reopen.

| Workload | Main data bytes | Root bytes | WAL bytes | Main growth |
| --- | ---: | ---: | ---: | ---: |
| One-byte fixed-size raw update, separately at 64 KiB, 1 MiB and 4 MiB | 16384 | 32768 | 16560 | 0 |
| Fixed-width integer SQL update, catalog containing 4 MiB of text | 32768 | 32768 | 32960 | 0 |

These witnesses establish neither constant CPU cost nor physical device write
counts, latency or an advantage over another engine. Catalog encoding/comparison/full
CRC work remains proportional to payload bytes. Native ASan/UBSan reports 26
passing tests and the installed consumer passed. Sixteen scoped analyzer checks,
five TSan cases and 19 generated coverage reports are retained; they imply no
complete structural coverage or exhaustive concurrent schedule claim.

The [snapshot-file fuzz model](snapshot-file-fuzz.md) defines a separate bounded
corrupt-file campaign; its final runtime result belongs to the linked evidence.
The observer does not model every native short syscall, EINTR, real full
filesystem, allocation path or volatile/durable device state.

Resource bounds, OS completion and an eventually available filesystem are
environment assumptions, not fairness or latency guarantees. Physical power
loss, architecture-wide SQL conformance, disk-space reclamation, record-level
incremental encoding and the standalone pager's integration remain open.
