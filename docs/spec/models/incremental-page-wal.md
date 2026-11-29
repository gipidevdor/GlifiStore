# Incremental fixed-page redo WAL model

- Status: prior design implemented and exercised by a bounded local macOS campaign
- Requirements: GFS-STORAGE-001, GFS-MACOS-001, GFS-CPP-POLICY-001
- Decision: [ADR 0008](../../adr/0008-incremental-page-wal.md)
- Representation: [container v2](../storage-v2.md)
- Composition: [operational models](../operational-model-v1.md),
  [native VFS](storage-foundation.md#native-file-and-vfs),
  [fault observation](../snapshot-fault-model-v1.md),
  [engine publication](engine-concurrency.md)
- Verified source: `54b5bbdc78adc8ba04bdbf7135ca17991240a1f7`
- Evidence: [page-WAL v2 local campaign](../../../engineering/evidence/page-wal-v2-local-2026-11-29/README.md)

Use `M=(Q,D,Sigma,->,Q0,Inv,Out)` as defined by the operational-model contract.
The protocol descriptions are **[I]**, implementation-derived from
`src/storage/snapshot_file.cpp` and the declared native VFS contract; the bounded
test observations are recorded below. Universal initialization, preservation and
refinement obligations remain **[P]**. The model is not a formal proof,
qualification or exhaustive state space. These result annotations are reporting
changes after the immutable verified source commit, separately identified from
its tested source tree.

## Owners, modes and initial predicate

`Q={unopened,classifying,reconstructing,replaying,healthy,prepared,wal_armed,
wal_committed,applying,publishing,retiring,poisoned,rejected,destroyed}`.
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

`Init` requires a fresh, unopened C++ owner and a supplied path. Opening may create
a previously absent main file, but an existing empty file is corruption. A
recognizable v1 main file is an unsupported input, not an initialization request.
Factory failure returns no owner; a failed creation/recovery need not leave all
external bytes unchanged. The special v1 rejection does preserve main/WAL bytes.

## Descriptors and bounds

Let `B=16384`, `A=32768`, `Lmax=64 MiB`, `P(L)=ceil(L/B)` with `P(0)=0`.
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

## Guarded transitions

| Transition | Guard, effects and visible outcome |
| --- | --- |
| unopened -> classifying | Open and exclusively lock main. Check recognizable incompatible v1 before any WAL open/create. A recognized v1 returns `unsupported` with both files unchanged. New files receive both empty v2 roots and synchronization/creation-directory handling. |
| classifying -> healthy | Select structurally valid highest root; peers must agree on identity and equal-generation descriptors. Classify WAL first. With empty/incomplete WAL, validate selected logical payload extent, complete CRC and final padding; then retire incomplete bytes if needed. Cache this snapshot. |
| classifying -> reconstructing | A complete WAL validates in full and binds the database identity. Selected root exactly matches its base or target descriptor. Do not require the selected old payload CRC or extent before overlay. Allocate bounded target and overlay all validated after-images on unchanged main bytes. |
| reconstructing -> replaying | Every required new page is framed; all unframed target bytes exist in main; target final padding is canonical and complete target CRC matches. The predicted extent after all framed writes is page aligned: an unaligned tail beyond all frames rejects. This is the first transition permitting recovery main writes. |
| replaying -> publishing -> retiring -> healthy | Apply every framed image idempotently; sync main; write/sync first target root and its peer; resize WAL to zero and sync it. Cache the complete target. Repeating open/recovery has the same target outcome. |
| classifying/reconstructing -> rejected | Invalid roots, complete malformed WAL, unsupported generation/identity/descriptor, missing unmodified bytes, bad reconstructed checksum or bounds return an error and no handle. Complete invalid WAL is retained; no replay main writes precede validation. |
| healthy -> prepared | Validate successor generation and payload bounds, copy the next payload and prepare complete changed-page metadata and owned image-source bytes before arming persistence. Frame encoding can subsequently use bounded stack buffers without new ownership allocation. Admission failure returns known rejection; cached state and file bytes remain unchanged. |
| prepared -> wal_armed | Set poison before the first WAL resize/write. Clearing an old empty WAL is still an externally effective operation. |
| wal_armed -> wal_committed | Write full header, ordered page frames and footer; synchronize WAL successfully. No main page mutation precedes this boundary. |
| wal_committed -> applying -> publishing | Write each frame at its fixed logical address; sync main; write and sync root slot `target_generation % 2`, then write and sync its peer. Retained physical tail is never made logical without a new required frame. |
| publishing -> retiring -> healthy | Empty/sync WAL, move prepared payload into the cached snapshot, clear poison and return success. Publication to SQL readers follows the existing prepared immutable-catalog protocol. |
| wal_armed/wal_committed/applying/publishing/retiring -> poisoned | Any returned operation failure or translated allocation failure returns `indeterminate`. Earlier effects may remain; a retry cannot assume rollback. Reads and commits reject until owners close and reopen reconciles. |
| healthy -> healthy | Read returns the cached owned snapshot copy. A failed copy returns admission error without changing health. Generation/admission rejection does not arm the WAL. |
| poisoned -> poisoned | Read/commit return `indeterminate` without attempting fresh persistence. |
| any live state -> destroyed | Owner destruction releases native handles once; best-effort close is not an acknowledged commit or qualified durability event. |

An abrupt process exit is not a returned error. A fresh open classifies the bytes
left by the admitted interruption model; injected observation must be detached
unless recovery itself is the separately enumerated campaign. Native errors may
have prefix effects even when an operation did not return success.

## Safety invariants and observable outcomes

**IPW-1:** only one native owner modifies a main/WAL pair, and only one SQL commit
authority publishes its catalog. Active SQL snapshots retain immutable memory.
**IPW-2:** before complete WAL synchronization, no main data page is modified by
that commit. During application, the committed redo transaction is retained.
**IPW-3:** every complete WAL is validated and its reconstructed complete target
CRC/padding checked before the first recovery write. No unvalidated page ID
becomes a native file offset.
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
**IPW-8:** recognizing v1 causes `unsupported` before any WAL side effect. There
is no automatic migration or automatic deletion of user data.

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
Complete malformed WAL and v1 rejection fixtures compare the resulting files
to require no replay/main mutation, and v1 rejection preserves an existing WAL
or leaves an absent WAL absent.

`tests/fault_tests.cpp` records and enumerates its bounded commit/recovery traces,
requiring each selected fault to fire, comparing exact generation/payload and
SQL values, checking poison and reopening twice with injection detached. The
retained local result is 702 injected cases: 392 returned errors plus 310 abrupt
process exits. Its 328 sampled-prefix cases are a subset of those 702.

| Successful baseline | Logical before/after events |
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
counts, latency or an advantage over SQLite. Catalog encoding/comparison/full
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
