# Same-extent page access and commit through snapshot v2

- Status [I] reviewed implementation
- Requirements GFS-PAGE-WAL-001, GFS-STORAGE-001
- Decision [ADR 0019](../../adr/0019-same-extent-page-commit.md)
- Composition [v2 commit protocol](incremental-page-wal.md), [fixed-width UPDATE](fixed-width-v2-point-update.md)

The single SnapshotFile owner already caches the complete committed payload.
The additional operations describe its layout, copy one generation-checked
logical page into caller-owned storage and submit a sorted set of complete
after-images for a same-length commit. SnapshotFile remains the only WAL,
root, generation and checkpoint authority. These operations do not change
the v2 container or catalog codec.

## Owners, states and modes

Control states are `Healthy`, `Preparing`, `Armed`, `Poisoned` and `Closed`.
A freshly opened owner enters `Healthy` after the existing recovery or
initialization contract has validated the root, payload and final padding.
The data state contains the selected descriptor, validated cached snapshot,
native handles and, during one call, borrowed input descriptors and private
dirty-page metadata. The owner and every caller externally serialize
operations. There is no live native page borrow, asynchronous retention,
or concurrent use of a writable buffer inside a call.

The complete-snapshot and fixed-width modes remain admitted. The page-image
mode only addresses zero-based existing logical pages. Callers supply one
or more immutable full page images, with increasing distinct IDs, in a
synchronous operation. Input and destination storage remain alive and
externally serialized. Reads copy into independent caller memory.

## Guarded transitions

| Event | Guard, effect and outcome |
| --- | --- |
| Describe | Healthy returns the committed generation and logical payload size. Poisoned returns `indeterminate`. No memory proportional to payload size is allocated. |
| Read page | Require a healthy owner, matching generation, in-range ID and an exactly 16 KiB destination. Copy logical bytes and fill any final padding with zero. Generation mismatch gives `conflict`. Bad page ID or destination extent gives `invalid_argument`. Rejected reads do not touch the destination. No file transfer occurs. |
| Submit page batch | Require healthy next-generation admission, nonempty ordered distinct in-range IDs, exact complete images and zero final padding. Invalid lists or images give `invalid_argument`, wrong generation gives `conflict`, resource rejection before arm gives `limit`. None changes the cached snapshot or either file. |
| Prepare | For each examined existing page, skip an image identical to the cached logical bytes. Compute the CRC difference for same-length replacements and advance across the unchanged suffix. XOR that difference into the selected root's CRC. Retain only IDs and immutable spans for changed images. |
| Arm | Obtain the existing serialized WAL commit authority through the shared page writer. The header/footer, frame order, writeback, main synchronization, root protection and WAL retirement follow the v2 sequence. A batch containing only unchanged bytes still advances the generation with zero frames. |
| Acknowledge | After shared writer success, copy the changed logical portions into the existing cache, advance its generation and return to `Healthy`. The copies cannot allocate. |
| Reject after arm | Return `indeterminate`; cached publication remains inaccessible. The existing reopen algorithm reconciles old or target state. There is no automatic retry. |

## Safety and refinement

Page admission precedes offsets. A full image for a partial final page must
carry canonical zeroes past the logical byte extent. CRC32C is affine in the
state for inputs of the same length. XOR of checksums of the old and new
logical bytes cancels the affine constant and yields their linear
difference. Shifting that difference through the unchanged suffix and
XORing disjoint page differences produces the complete target CRC. The
existing fixed-patch zero-byte transforms supply the shift. End-to-end
refinement compares every resulting checkpoint byte against full encode
using the same database identity and generation.

There are at most 4096 descriptors by the v2 extent limit. Preparation
examines only submitted pages and their logarithmic checksum suffix shifts.
The changed-page list owns IDs and spans but no page bytes. It allocates
all metadata before arm. The existing writer constructs one frame and one
page transfer at a time. Page commit changes neither payload size nor
generation increment rules. It does not provide page allocation,
deallocation, lazy open, SQL integration or a second persistence format.

Required witnesses cover stale reads and writes, destination rejection
preservation, repeated/out-of-order IDs, empty batches, full plus partial
page changes, nonzero final padding, unchanged batches, exact complete
checkpoint equivalence and interrupted apply followed by exact replay.
Verify logical written-byte bounds from the shared writer and prove the
pre-arm paths do not call it. Physical power-loss and exhaustive allocation
faults remain outside the local evidence.

## Point lookup from a v2 generation

Status [I] reviewed composition. The caller owns a tree root, the exact
height and the expected v2 generation. It serializes access to SnapshotFile
and retains the key for the call. Index PageIds are one-based. Index id
`p` reads logical v2 page `p - 1` only when all 16 KiB belong to the
committed payload. The v2 header and opaque payload own no tree metadata.

After current-generation admission, traversal uses the existing checked
branch/leaf routing and its 16-level bound. A private 16 KiB scratch image
receives each page in turn. The previous page view is released before that
image is overwritten. The routine returns a record id or absence. A root
outside full-page extent gives `invalid_argument`; an invalid child gives
`corruption`. Preserve the established leaf/branch decoder outcomes.
Poison or generation conflict rejects before navigation. The cache is
read-only throughout and destination keys/records do not escape as borrows.

A bounded native fixture stores row-record and index pages as an opaque
v2 payload. It passes a Foundation-prepared insertion plan's images and
row-page bytes to the same-extent writer, then validates the new root
through v2 after reopen. It holds root/height in the fixture rather than
introducing durable root metadata. Verify both the old and new paths
against the new generation in the same file and reject stale-generation
lookups. The caller still owns reserved page IDs and the authority to
publish, retain or retire roots.
