# Parallel v2 WAL frame preparation

- Status [I] default-enabled for eligible full snapshot commits
- Requirements GFS-PARALLEL-001, GFS-PAGE-WAL-001 and GFS-STORAGE-001
- Authorities [engine worker admission](parallel-engine-admission.md), [incremental page WAL](incremental-page-wal.md), and [snapshot fault model](../snapshot-fault-model-v1.md)

## State and modes

`Q = {Discovered, Armed, PreparingWindow, Joining,
WritingWindow, Footer, Returned, Rejected}` with `Q0 = {Discovered}`
describes the full v2 commit's frame stage. The database caller retains the
file owner under the commit mutex. Page discovery and payload CRC have
completed. The ordered page list, logical page images, target descriptor,
and the original WAL header and footer are fixed. The caller owns the
checksum slots and one reusable encoded frame. All borrowed buffers live
through completion.

The engine can supply its existing executor for qualified work. Storage
checks the actual changed-frame count before requesting executor creation for
frame preparation. Admission requires at least eight changed frames, enough
frames to meet the configured threshold, and multiple configured participants.
The default engine policy selects
parallel preparation at the measured threshold. A zero value at the private
storage boundary means disabled. Public threshold options reject zero.
Standalone snapshot APIs and incremental patches retain their serial
frame preparation.

| State and guard | Transition and outcome |
| --- | --- |
| `Discovered` | Compute and retain the same WAL header and footer and arm the file. The caller truncates the WAL and writes its header in the original order. Native errors preserve the existing failure mapping. |
| `Armed` or `WritingWindow`, more frames remain | Select the next contiguous window of up to 64 ordinals. With an admitted executor and at least eight frames in the window, lend the inputs and exclusive checksum slots to a synchronous batch. Smaller tails use the serial frame encoder on the caller. |
| `PreparingWindow` | Compute each assigned CRC32C over the little-endian page number, zeroed checksum and reserved bytes, logical image and canonical zero padding. Tasks write disjoint checksum slots. They acquire no locks and perform no native I/O. |
| `Joining`, batch succeeds | Use the checksums only after every started task acknowledges completion. Transition to `WritingWindow`. |
| `Joining`, batch fails, including error reporting allocation failure | Discard the private results after quiescence. Encode and checksum the remaining frames on the caller in the original sequence. |
| `WritingWindow` | Encode and write one frame at its established offset per call in order. A failure stops subsequent attempts. Reuse checksum slots only after the caller consumes their window. |
| `Footer`, every frame was written | Write the same footer and continue with the original WAL synchronization, main-file publication and retirement sequence. |

## Invariants and refinement

- The ordered frame assigned to ordinal `i` is `encode_frame(pages[i],
  images.get(i, pages[i]))`. Each encoded byte and frame checksum equals
  the serial encoder. Both paths use the same frame encoder. The worker
  streams the same input into the storage CRC32C and advances its raw
  remainder through any zero padding. Its checksum slot names exactly one
  immutable image and ordinal.
- One reusable 16,400-byte frame and at most 64 32-bit checksums bound the
  caller's staging buffers. Each checksum belongs to one task range.
  The extent cap bounds frame counts, index arithmetic and write offsets.
- The first persistent effect, poison boundary, per-frame write calls,
  offsets, sizes, thread-confined fault observer and retirement sequence
  are the existing v2 operations. Workers never reach the native file.
  A serial fallback cannot repeat a written frame because preparation
  precedes all writes in its current window.
- Checked native failures still map to the original post-arm indeterminate
  result. A refused batch selects serial execution. Recovery sees the same v2 WAL
  layout and validates it using the established replay rules.

Verification compares serial and parallel bytes, write events and reopened
snapshots under faults before the footer and after synchronization. Witnesses
cover a short final image, more than one window, incomplete trailing windows,
and an occupied shared executor. Retained native timings must distinguish
frame-stage preparation and writes from durable synchronization.
