# Independent Foundation pager and buffer pool

`PageFile` and `BufferPool` are isolated Foundation components. The SQL engine
currently persists catalogs through `SnapshotFile` and its separate WAL, defined
in the [snapshot container v2 specification](storage-v2.md). The
`GLIFP001` Foundation format is an experimental test format, not a second official
database runtime, an alternative SQL persistence backend, or a compatible `.gsdb`
container. Integration with the transaction WAL and the final page layout remains
open. Use a separate test filename such as `foundation.pages`.

The pager supports payload sizes 4096, 8192, 16384 (default), and 32768 bytes.
Page identifiers are 64-bit and begin at one. A configured allocation limit of
1 through 65536 pages bounds metadata and offset arithmetic. Both settings are
persisted; reopen requires the same settings. Every method requires external
serialization. Exclusive native file locking rejects additional open owners.

## Allocation metadata

Two fixed 16 KiB metadata slots precede page records. Every unsigned integer is
little-endian and every checksum uses the [CRC32C convention](storage-v2.md#encoding-and-bounds).

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 8 | ASCII `GLIFP001` |
| 8 | 4 | Format version, 1 |
| 12 | 4 | Metadata slot size, 16384 |
| 16 | 4 | Page payload bytes |
| 20 | 4 | Configured maximum page count |
| 24 | 8 | Allocation-map generation |
| 32 | 8 | Allocated page count |
| 40 | 4 | Bitmap bytes, `ceil(maximum_pages / 8)` |
| 44 | 4 | Whole-slot CRC32C, checksum field zeroed |
| 48 | 16 | Reserved zero |
| 64 | variable | Allocation bitmap, low bit first; bit zero names page 1 |
| following | remaining | Reserved zero |

Unused bitmap bits must be zero and the population count must match the declared
allocation count. Generation zero has an empty allocation map. If both slots are
valid, settings must agree; equal generations must contain identical bytes. The
highest valid generation is selected and allocated extents must fit in the file.
The file may extend past the last allocated record up to the end of the last
record allowed by its geometry. A retained free record or a partial free record
within that bound is admissible. One invalid slot can be tolerated. No checksum
bypass or salvage mode exists.
[ADR 0040](../adr/0040-pager-file-extent.md)

After the metadata is admitted, both creation and reopen require the native
parent directory request before returning an owner. Reopening neither updates
the maps nor requires a page write. A failed request returns the native error
and leaves valid existing maps available for checked retry.
[ADR 0026](../adr/0026-pager-directory-admission.md)

An allocated record begins at
`32768 + (page_id - 1) * (32 + page_payload_bytes)`. Its 32-byte header is:

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 8 | ASCII `GLIFD001` |
| 8 | 8 | Page id |
| 16 | 4 | Payload bytes |
| 20 | 4 | Payload CRC32C |
| 24 | 4 | Header CRC32C, checksum field zeroed |
| 28 | 4 | Reserved zero |

Exactly one fixed-size payload follows. Reading verifies header, identity, size
and payload checksum. `read()` returns an owning vector. `read_into()` borrows an
exactly page-sized writable span for the call. Rejected arguments and header
failures leave the span untouched. A payload transfer or checksum failure can
leave unverified bytes in the span. A freed page is inaccessible. Reallocation
first writes a fresh zeroed page so old payload bytes are not exposed through
the API.

Allocation writes and synchronizes the zeroed record, then publishes and
synchronizes each metadata slot. Deallocation publishes both metadata slots.
The [free-page model](models/page-file-free-map.md) bounds lowest-page selection
and stages the bitmap change before adopting it after both synchronized writes.
Allocation-map generation exhaustion is rejected. Ordinary page writes update
the existing record in place; `sync()` must succeed before a caller treats them as
synchronized. There is no atomic multi-page transaction and no crash-safe page
update guarantee. A write or sync error may be indeterminate and poisons the
open pager, even when allocating the diagnostic fails. In that case the
`indeterminate` error can carry an empty message. A corrupt page or read I/O
failure also poisons the pager. If allocating its first read diagnostic fails,
the read reports `indeterminate` with an empty message. Reopen is required for
further operations and may itself reject damaged data. Deallocation leaves the
file extent unchanged.

## Buffer ownership and synchronization

`BufferPool` admits a fixed positive number of frames, with at most 64 MiB of
resident frame payloads plus at most one page of transient loading storage.
Metadata and control structures add bounded per-frame overhead. LRU selection
uses the most recent successful pin and can only evict unpinned frames. Pools
larger than eight frames use a bounded resident directory and exact LRU heap.
[Indexed metadata model](models/buffer-pool-index.md)

A cache
miss reads and verifies its replacement into one reusable staging buffer before
writing a dirty victim. A failed staged read leaves the existing frame and its
dirty bytes alone. A successful miss writes a dirty victim before replacing it.
`flush()` writes dirty frames and synchronizes the file, including prior dirty
evictions. It rejects while any frame remains pinned. Exhaustion with all frames
pinned returns `busy`. The [page-read model](models/page-read-staging.md)
specifies admission, replacement and failure outcomes.

`PagePin` is move-only. Its spans expire when the pin is released or moved; it
retains the frame, pool state and backing file even after `BufferPool` is
destroyed. `mutable_bytes()` marks the frame dirty before returning the span.
Access through pins to the same page must be externally serialized. Pool control
operations serialize their own metadata, but this does not make mutable spans
safe for simultaneous access.

Copying a pool handle shares its cache, dirty marks and pin accounting.
Moving a handle transfers that share. The moved-from handle reports zero
capacity and returns `closed` from `pin()`, `flush()` and `invalidate()`.
Assigning an active handle restores its use. Assignment and destruction of
one handle require external serialization against calls through that handle.

Pool destruction does not flush and cannot report a flush failure. Callers must
explicitly call `flush()` and check its result before discarding dirty data.
I/O/corruption failures poison the pool until all pins and the pool are discarded
and the backing pager is reopened as necessary. Read admission and invalid page
errors do not poison the pool.

Cache coherence requires more than serialized calls. Before a direct `PageFile`
write, deallocation, or a write through another pool, callers must invalidate the
corresponding page in every other pool. `invalidate()` rejects pinned pages and
explicitly discards dirty cached bytes. Deallocation without invalidation can
leave a cached stale page and violates this Foundation API contract. The future
integrated buffer manager must own page mutation and allocation together.

## Verification limits

`tests/page_tests.cpp` checks every page size, bounded allocation and reuse,
reopen settings, zeroing, exact-size borrowed reads and writes, exclusive
ownership, invalid ids, pin exhaustion and moves, shared pins, LRU dirty eviction,
failed replacement preservation, repeated eviction and reopen, explicit flush,
invalidation and deallocation, retained-pin lifetimes, header and payload
corruption, poisoning, and rejection of destroyed allocation roots. Process-kill
recovery, disk-full behavior, torn writes, physical power loss, transaction WAL
integration and page-size performance comparisons remain open.
