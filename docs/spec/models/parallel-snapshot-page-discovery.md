# Parallel v2 snapshot page discovery

- Status [I] enabled by default for eligible full-snapshot page discovery
- Requirements GFS-PARALLEL-001 and GFS-STORAGE-001
- Authorities [engine worker admission](parallel-engine-admission.md), [incremental page WAL](incremental-page-wal.md), [bounded executor](../concurrency-v1.md), and [snapshot fault model](../snapshot-fault-model-v1.md)
- Implementation [engine admission](../../../src/core/database.cpp) and [full snapshot commit](../../../src/storage/snapshot_file.cpp)

## State and modes

`Q0 = {Admitted}` and `Q = {Admitted, Acquiring, Comparing, Joining, Collecting,
Prepared, Rejected}` describe the work before the v2 commit arms the file. The
initial predicate requires a healthy, exclusively accessed file owner, an admitted
successor generation, and both logical payloads bounded by the v2 extent limit.
Data includes the two payload borrows, their page counts, the worker limit and
threshold for the owning database, and private comparison results. The modes
are serial discovery and bounded parallel discovery. The
`enable_parallel_snapshot_pages` flag defaults to true. The default
`snapshot_min_shared_pages` threshold is 256. Standalone snapshot calls use
serial discovery.

The engine caller retains its database state and owns the successor until the
synchronous commit returns. The existing commit mutex serializes access to the
cached predecessor and successor metadata. The caller treats both byte ranges
as immutable while workers can borrow them. Each worker writes only its own
comparison slots. Worker callbacks perform byte comparisons and store marks in
ordinary disjoint C++ objects. The caller acquires the optional executor under
its owner mutex and releases that mutex before attempting batch admission. No
executor callback in the engine acquires the commit mutex or executor owner
mutex. The caller retains the commit mutex across the synchronous work and the
existing persistence sequence. Racing for the admitted executor batch has a
serial fallback.

## Guarded transitions

| State | Guard and action | Successor |
| --- | --- | --- |
| `Admitted` | Compute `shared = min(old_pages, new_pages)`. If parallel discovery is disabled, the worker count is one, or `shared` falls below the configured threshold or two pages, use the existing serial comparison. | `Collecting` |
| `Admitted` | If the parallel guards pass, request the owning database's bounded executor. | `Acquiring` |
| `Acquiring` | On executor unavailability or allocation failure while obtaining the optional pool, use the serial comparison. Only the caller performs this fallback. | `Collecting` |
| `Acquiring` | With an available executor, submit a bounded batch of nonempty contiguous ranges partitioning `[0, shared)`. | `Comparing` |
| `Comparing` | For each assigned page, compare its old and new logical image using the same zero-padding rule as the serial path. Record whether the images differ. | `Joining` |
| `Joining` | On success, wait for the executor's completion acknowledgements before reading the marks. On a returned batch error, discard marks and use the serial comparison after quiescence. Admission `busy` has run no callback. | `Collecting` |
| `Collecting` | Gather differing shared page ordinals in increasing order and append the new tail pages in increasing order. Use the serial CRC or the exact joined checksum and prepare the commit descriptor. | `Prepared` |
| `Collecting` | If allocating the ordered page list fails, return `limit` under the existing pre-arm mapping. The cached snapshot and files retain their admitted state. | `Rejected` |
| `Prepared` | Hand the ordered pages and immutable payload to the existing commit sequence. File mutation, cache installation, native I/O errors and recovery follow the v2 model. | Existing v2 commit transitions |

## Safety, bounds and refinement

- A logical image includes zeroes past its current logical length. In particular,
  reducing the length of the last retained page changes its image only when a
  removed byte was nonzero. Increasing the length inside that page changes the
  image only when a new byte is nonzero. Every wholly new page is written even
  when its bytes are zero. Pages beyond the successor extent are excluded.
- At most 4,096 shared pages, 16 participants including the caller, at most one
  task per participant, and at most one byte-sized comparison slot per shared
  page bound this work. Existing extent checks bound all page offset products.
  Workers use the existing executor's publication and completion protocol. A
  successful batch assigns every shared page exactly once. A failed batch has
  no use for its partial marks, and no callback survives its returned result.
- The ordered vector is exactly the serial projection of differing shared pages
  followed by the new tail. With the same descriptor and payload, the commit
  therefore produces the same frame bytes, write offsets, WAL and checkpoint
  bytes, and acknowledgement point. The caller performs all native file
  operations in the existing order and retains the thread-confined fault observer.
- Callers must uphold the file owner's external serialization and synchronous
  borrow lifetimes. Cancellation, executor overlap and worker destruction use
  the executor contract. The file owner or transaction cannot be destroyed
  during the commit. This bounds participation and scratch, and leaves wall time
  and scheduler fairness to the native implementation.

The refinement maps each worker mark to the pure serial image comparison at its
ordinal. The ordered gather removes scheduling from the page list seen by the v2
protocol. The `parallel_snapshot_pages` witness in [fault_tests.cpp](../../../tests/fault_tests.cpp)
compares serial and parallel behavior for uneven partitions, a short final page,
growth, shrink, sparse changes and new zero pages. It injects failures around
WAL preparation, sync and checkpoint writes and compares the ordered native
events, raw bytes and reopen results. Independent executor tests check the
overlapping-batch contract used by serial fallback. [Default admission](default-parallel-admission.md)
governs the selection of eligible operations. [Snapshot CRC32C](parallel-snapshot-checksum.md) shares this batch when
both operators qualify. Its byte ranges are independent of page ordinals.
