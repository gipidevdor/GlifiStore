# V3 consuming staged publication [I]

Requirements `GFS-STORAGE-001`, `GFS-TX-001`, `GFS-PERF-RSS-001`,
`GFS-FINAL-PAGED-HTAP-001`.
Decision [ADR 0100](../../adr/0100-v3-consuming-staged-publication.md).
Implementation: [file owner and transport](../../../src/storage/paged/file.cpp) ·
[catalog publication](../../../src/catalog/paged_catalog_writer.cpp) ·
[native fault witnesses](../../../tests/paged_storage_tests.cpp).
Composition: [private commit staging](v3-private-commit-staging.md),
[bounded transfer](v3-bulk-commit-transfer.md), [COW intent](v3-cow-intent.md),
[deferred home checkpoints](v3-deferred-home-checkpoint.md).

## Ownership and guarded transitions

The existing serialized file writer and private catalog plan own their exact
candidate pages. Each synchronous positional read or write borrows only its
admitted window and completes before the next operation. The ordinary borrowed
`StagedPageImages` commit retains its existing reusable owner contract.
A separate consuming call may receive the private catalog plan's exclusively
owned staged sequence. It still validates the current physical scratch bytes,
ordered frames, quota, credits and target boundary before arming.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Healthy, admitted private staged owner | Perform the existing pre-arm reads and all validation, including settlement of any earlier retirement before arming. | Definite rejection leaves the source owner and previous generation available. |
| Armed, ordinary or deferred full-image WAL | Transfer every checked frame and complete footer using the existing current scratch reads, then finish any required alignment. | Exact complete record at the existing physical coordinate. Earlier failure retains original indeterminate outcome. |
| Complete full-image record transferred, consuming mode | Destroy the exclusively owned unlinked scratch descriptor and its resident page buffers before WAL synchronization. No further source callback may run. The independent replay window, when allocated, outlives installation. Keep the original bounded transfer wrapper alive through synchronous return. | Only WAL bytes and the unchanged original main boundary are needed for next steps. No extra durability action is performed by scratch destruction. |
| Armed metadata-only COW or separately sealed intent | Transfer every admitted fresh home image from its current source window and match the existing complete ordered digest. | Exact provisional fresh home tail, under the existing synchronized marker. |
| Complete fresh transfer and verified digest, consuming mode | Release the scratch descriptor and resident page buffers before the next home/anchor synchronization. No source callback remains reachable. | Existing complete-tail extent, digest and native barrier requirements still apply. |
| Source released | Complete the original WAL sync, actual WAL replay when required, main-anchor and seal barriers, and applicable retirement. | Original success or indeterminate outcome. No durable byte or recovery authority depends on private scratch. |

A successful consuming call closes the staged image owner. An armed error after source release leaves that owner closed as well. Its catalog plan
retains target anchor, logical accounting, construction and ranked-directory
witnesses independently of those image buffers. A definite pre-arm failure
keeps the staged owner open. An armed failure requires existing reopen and
reconciliation even when it happens before the final source use. The borrowed
low-level call keeps the source available under its original contract and
never uses this early release path. No new writer, native sync, WAL record, memory-map lifetime, recovery case or
file format is introduced by this release transition.

## Invariants and bounds

The source release is sequenced after the last completed use of any borrowed
page image, private read buffer or transport span. Before arming, no consuming
release is permitted. A full-image installation reads the actual synchronized
WAL afterward; its replay buffer is separately owned or uses the original
bounded replay scratch internal to that operation. A metadata intent requires
no source pages once its actual complete home transfer digest matches. The
ordinary recovery proof is therefore unchanged, including all cut points before
and after release. Closing the private unlinked descriptor cannot publish a
catalog generation or replace a named database path. No actual durable byte
is removed. All expected I/O and data checks that preceded the source's final
use remain in their original order.

For F frames of P bytes, staged admission and transport still cost O(FP) bytes
and checked work and retain their existing bounded transfer windows. The release
performs O(1) owner cleanup with no I/O requirement beyond native descriptor
close and the system's own unlinked-file resource reclamation. It may avoid
retaining dirty scratch pages and their disk allocation through subsequent
full synchronization requests. No claim is made that the filesystem discards
all earlier writes or reduces synchronization latency without measured native
evidence. Earlier scratch transfers, durability barriers and complete logical
record quotas are unchanged.

Verify the consuming and borrowed paths against independent main/WAL byte
oracles and pinned snapshots, ordinary resident and staged controls, fresh
COW/sealed and deferred prefix shapes, definite pre-arm scratch failure and
retry, post-arm and post-release native cut points, unchanged recovery and
closed-source outcome. Compare native load, durable acknowledgement, checkpoint,
combined time, peak RSS, private and durable bytes and reference outcomes at
paired actual prior and candidate sources.

## Bounded automatic large fresh-tail COW selection [I]

The native public SQL owner additionally chooses the existing metadata-only
COW transport for a large candidate under `enable_large_cow_commit` (default
true). Its internal threshold is 4,096 full logical frames, corresponding to
64 MiB of main page images. A low-level File owner keeps the ordinary default.
The public `enable_cow_commit` preference continues to request the existing
broader admitted positive-frame domain. An explicitly selected sealed-intent
profile disables the automatic policy; explicit COW and sealed preferences
retain their existing dispatch priority when combined. Neither preference
changes the full logical WAL quota, frame bytes or page format.

The catalog writer retains its ordinary root reuse allowance throughout
private preparation. At the final exact frame count it may prefer a fresh
RootSet, or declare that preference from a separately checked minimum and
maximum frame bound for a narrow candidate path. The fresh root still has to
fit the main and WAL limits. Otherwise ordinary reuse and placement remain
available. Storage independently requires an alternating successor, exact
complete ascending fresh extent, final sole RootSet, unchanged empty credits
and allocation ledgers, all checked page images and exact stable predecessor.
Unsupported candidates retain the original ordinary or selected sealed mode.
No old-page modification, reclamation or other new durable authority follows
from selecting the large policy. The bounded deferred fresh-prefix policy
continues to use its existing separate small-record admission.

The selected large mode uses the complete existing COW marker and recovery
relation. Immediate retirement remains mandatory in the default profile; an
independently selected deferred checkpoint uses the previously admitted
installed-record retirement. This eliminates the full-image WAL write and its
actual replay read only where the COW model protects the complete unchanged
base and its fresh tail. It retains all required metadata, home and retirement
barriers and the complete logical quota admission. Time remains O(FP) for
checking and transferring F frames of P bytes, but requested WAL bytes become
160 rather than F complete frames plus framing. The full-image reader and
ordinary publication remain callable under their original contract.

Retain paired native Release measurements against the actual prior default
public source, the current explicitly forced ordinary route and explicit COW
control, with exact reopened all-cell oracles, requested sync and private/main/WAL
transfer counters, RSS, setup, acknowledgement and final checkpoint costs.
Include below-threshold, boundary, large, quota-constrained, root-reuse, credit,
explicit sealed, snapshot and recovery cases. Default selection requires this
qualification; an opt-in selection remains available for independent trials.
The existing physical device qualification remains open.

The [local native qualification](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/README.md) exercises the requested sync and recovery witnesses and 72 independent bulk observations. At one million rows by thirty columns, automatic admission has a paired durable ratio of 0.798 and a write ratio of 0.674. The below-threshold 10k default has a paired durable ratio of 1.083 with the ordinary write volume. Native default enablement is limited to the admitted large fresh-tail shape.
