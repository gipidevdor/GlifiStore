# Parallel v2 WAL frame preparation

- Status [I] default-enabled for eligible full snapshot commits
- Requirements GFS-PARALLEL-001, GFS-PAGE-WAL-001 and GFS-STORAGE-001
- Authorities [engine worker admission](parallel-engine-admission.md), [incremental page WAL](incremental-page-wal.md), and [snapshot fault model](../snapshot-fault-model-v1.md)

## State and modes

`Q = {Discovered, PreparingScratch, Armed, PreparingWindow, Joining,
WritingWindow, Footer, Returned, Rejected}` with `Q0 = {Discovered}`
describes the full v2 commit's frame stage. The database caller retains the
file owner under the commit mutex. Page discovery and payload CRC have
completed. The ordered page list, logical page images, target descriptor,
and the original WAL header and footer are fixed. The caller owns the
temporary frame window and retains all borrowed buffers through completion.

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
| `Discovered`, frame workload qualifies and the pool is available | Try to allocate scratch for at most 64 contiguous WAL frames. Allocation failure selects the serial scheduler. Allocation happens before arming and has no observable failure itself. |
| `Discovered` or `PreparingScratch` | Compute and retain the same WAL header and footer and arm the file. The caller truncates the WAL and writes its header in the original order. Native errors preserve the existing failure mapping. |
| `Armed` or `WritingWindow`, more frames remain | Select the next contiguous window of up to 64 ordinals. With scratch and at least eight frames in the window, lend its inputs and exclusive output slots to a synchronous batch. Smaller tails or unavailable scratch use the serial frame encoder on the caller. |
| `PreparingWindow` | For each assigned ordinal, encode its little-endian page number, canonical zero padding and frame CRC32C. Tasks write disjoint frame slots. They acquire no locks and perform no native I/O. |
| `Joining`, batch succeeds | Use scratch only after all started work acknowledges completion. Transition to `WritingWindow`. |
| `Joining`, batch fails, including error reporting allocation failure | Discard the private results after quiescence. Encode and write each remaining frame on the caller in the original sequence. The optional scheduler failure is not a commit failure. |
| `WritingWindow` | Write one frame at its established offset per call in order. A failure stops subsequent attempts. Finished windows reuse their scratch only after the caller has consumed them. |
| `Footer`, every frame was written | Write the same footer and continue with the original WAL synchronization, main-file publication and retirement sequence. |

## Invariants and refinement

- The ordered frame assigned to ordinal `i` is `encode_frame(pages[i],
  images.get(i, pages[i]))`. Each encoded byte and frame checksum equals
  the serial encoder. The worker path and fallback use the same encoder,
  including initialization of reused slots and padding for short images.
- At most `64 * 16400` bytes of frame scratch are owned by one commit.
  Each output frame belongs to exactly one range. The existing snapshot
  extent cap bounds all frame counts, index arithmetic and write offsets.
- The first persistent effect, poison boundary, per-frame write calls,
  offsets, sizes, thread-confined fault observer and retirement sequence
  are the existing v2 operations. Workers never reach the native file.
  A serial fallback cannot repeat a written frame because preparation
  precedes all writes in its current window.
- Checked native failures still map to the original post-arm indeterminate
  result. Neither optional scratch exhaustion nor a refused batch changes
  the public failure contract. Recovery only sees the original v2 WAL
  layout and validates it using the established replay rules.

Verification compares serial and parallel bytes, write events and reopened
snapshots under faults before the footer and after synchronization. Witnesses
cover a short final image, more than one window, incomplete trailing windows,
and an occupied shared executor. Retained native timings must distinguish
frame-stage preparation and writes from durable synchronization.
