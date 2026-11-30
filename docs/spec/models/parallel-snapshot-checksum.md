# Parallel v2 snapshot checksum

- Status [I] enabled by default for eligible snapshot CRC32C
- Requirements GFS-PARALLEL-001 and GFS-STORAGE-001
- Authorities [engine worker admission](parallel-engine-admission.md), [snapshot checksum selection](snapshot-checksum-selection.md), and [incremental page WAL](incremental-page-wal.md)
- Implementation [engine admission](../../../src/core/database.cpp) and [full snapshot commit](../../../src/storage/snapshot_file.cpp)

## State and modes

`Q = {Selecting, Admitted, Computing, Joining, Prepared, Rejected}` with
`Q0 = {Selecting}` describes full v2 snapshot preparation. The database
caller owns the successor bytes and retains the file owner under the existing
commit mutex. The preceding snapshot and successor are immutable while the
batch runs. Each task holds only bounded spans and disjoint output slots.

Checksum admission is independent of page comparison. `max_workers > 1`
and a successor payload of at least two bytes meeting `snapshot_checksum_min_bytes`
make checksum work eligible, even if the old payload is empty. The positive
threshold defaults to 4 MiB. The database can borrow one executor for both
operations, as in the [page discovery model](parallel-snapshot-page-discovery.md).

| State and guard | Transition and outcome |
| --- | --- |
| `Selecting`, neither operation is eligible or the executor is unavailable | Prepare using the original serial operators. |
| `Selecting`, either operation is eligible | Borrow the shared executor if available. File-owner admission still checks the current extent and generation before accessing work intervals. Rejection preserves the supplied successor and the persisted bytes. |
| `Admitted`, executor and one or both operators selected | Submit one batch. Partition the checksum interval by logical byte offset and the page interval by shared page ordinal. Each partition has at most as many ranges as configured participants. Each task has at most one range from each partition. |
| `Computing` | Compute independent CRC32C values with the selected storage kernel and, if enabled, mark differing page images. The workers take no engine locks and perform no native I/O. |
| `Joining`, the batch succeeds | Use marks and checksum partials only after completion. Fold CRC32C results in byte order and gather differing pages in ascending ordinal order. Prepare the existing target descriptor. |
| `Joining`, the batch returns an error or error construction exhausts memory | After quiescence discard all batch outputs and recompute using the serial operators. A busy batch starts no callbacks. |
| `Prepared` | The owner submits the same target descriptor and page list to the existing commit sequence. Checked I/O errors, poison, cache update and recovery follow the v2 contract. |

## Invariants and exact refinement

- Checksum tasks cover each successor byte exactly once. Use its logical
  extent, including a short final byte range. File page padding is outside
  that extent. At most 16 `uint32_t` partials are needed. Both partitions
  retain their fixed shape and the caller waits for every worker before
  reading outputs or releasing the source bytes.
- Let `C(A)` be the existing complemented Castagnoli CRC with initial all-ones
  remainder and let `Z(n,x)` advance a 32-bit vector by `n` zero bytes. For a
  fixed suffix `B`, its raw update has form `Z(|B|,x) XOR F(B)`. The XOR of
  raw remainders for `A || B` and standalone `B` is therefore
  `Z(|B|, ~C(A) XOR 0xffffffff)`, which equals `Z(|B|, C(A))`. Applying both
  final complements cancels. Thus `C(A || B) = Z(|B|, C(A)) XOR C(B)`.
  Folding from zero in ordinal order yields the exact serial 32-bit result
  by induction. The raw zero-advance adapter acts on the complemented
  prefix bits by this identity, through the same linear transform.
- Page comparison uses the same canonical image predicate. If both operations
  are eligible, their work ranges may have different boundaries. Each range
  writes its own subtotal or marks. Consuming only joined success preserves
  the target CRC and ordered WAL frame bytes even on fallback.
- A prepared snapshot reaches the same caller-owned WAL sequence and poison
  boundary. Neither memory-only mutations nor standalone snapshot operations
  need an executor for checksums. Existing fixed and sparse commits retain
  their incremental checksum calculation.

Native witnesses should compare against the portable CRC and serial disk
bytes for a first large commit, uneven binary spans, growth and shrink.
Exercise checksum-only, page-only, combined, one-worker and below-threshold
modes, with injected WAL write and recovery failures on the integrated path.
Verify quiescence and busy fallback on the shared executor. These witnesses
bound local verification. [Default admission](default-parallel-admission.md)
connects the selected threshold to the paired native evidence.
