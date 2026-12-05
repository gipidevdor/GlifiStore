# Page reads and buffer-pool replacement

This model refines the independent [pager and buffer pool](storage-foundation.md)
under [GFS-PAGER-001](../../../engineering/project.json). It covers the borrowed
page-read API and the buffer-pool miss path. Page record bytes, allocation,
explicit synchronization and reopen behavior follow the
[Foundation pager contract](../pager-foundation.md).

## Borrowed page reads [I]

`Q = {Admitting, ReadingHeader, ReadingPayload, Ready, Poisoned}` and
`Q0 = {Admitting}`. Data includes the live `PageFile`, the page id, its validated
geometry, the header checksum and one page of destination storage. Modes are
`owned` and `borrowed`. An owned read allocates its result after header validation.
A borrowed read receives a live, writable span whose extent must equal the
configured page size. In both modes the caller externally serializes file
operations and access to the destination for the duration of the call. Spans
are borrowed only for the call. The borrowed destination must not alias cached
page data unless the caller can satisfy the pool's ordinary mutation discipline.

| From | Guard and effect | To and observable outcome |
| --- | --- | --- |
| `Admitting` | Reject poisoned file before checking arguments. | `Poisoned`, `indeterminate`. Borrowed destination unchanged. |
| `Admitting` | Reject unallocated id or borrowed span with wrong extent. | `Ready`, `invalid_argument`. No record I/O and destination unchanged. |
| `Admitting` | Admit id and extent. Read record header into private local storage. | `ReadingHeader`. |
| `ReadingHeader` | Reject native read failure or header mismatch. | `Poisoned`, first `io` or `corruption` error. Borrowed destination unchanged. |
| `ReadingHeader` | Header is valid. Reserve a page for the owned result or use the caller span. | `ReadingPayload`; owned allocation failure is `limit` in `Ready`. |
| `ReadingPayload` | Transfer the record payload into the destination and validate its checksum. | `Ready`, success with exactly one checked page. |
| `ReadingPayload` | Native read or checksum validation fails. | `Poisoned`, first `io` or `corruption` error. Borrowed bytes may contain an incomplete or unverified transfer and may be used only after replacement or a successful read. An owned result is not returned. |
| `Admitting` or owned preparation | Argument diagnostic or private payload cannot allocate. | `Ready`, `limit` with an empty message. No payload transfer has begun. |
| `ReadingHeader` or `ReadingPayload` | The native transfer or record validation cannot construct its failure diagnostic. | `Poisoned`, `indeterminate` with an empty message. The same destination rules apply as for the ordinary failure at this stage. |

**READ-01:** both modes use the same header, record identity, extent and checksum
validation. Successful borrowed reads allocate no page payload. The result reflects
the existing externally serialized file state at the read boundary.
A native transfer allocates only when constructing a failure diagnostic.
Record validation sets poison before constructing its diagnostic. In either
mode, the allocation-free result preserves poison even if the native transfer
throws before it can return an error. The two guards add constant work and
auxiliary space, with no additional transfer or buffer.

## Buffer-pool miss [I]

`Q = {Selecting, Staging, WritingBack, Installing, Ready, Poisoned}` and
`Q0 = {Selecting}`. Data includes the fixed frame descriptors, their pins and
recency clock, one private staging vector, and the shared pager. The pool mutex
serializes this whole relation. The selected victim is either empty or unpinned.
Orthogonal modes are victim occupancy and dirty state. Existing cache-hit,
all-frames-pinned and recency admission behavior is preserved.

| From | Guard and effect | To and observable outcome |
| --- | --- | --- |
| `Selecting` | Select a legal victim using existing LRU rules. | `Staging`; `busy`, `limit` and invalid id bounds still reject before record I/O. |
| `Staging` | Size private staging to one page and read the requested id through the borrowed API. | `WritingBack` when the victim is dirty, otherwise `Installing`. |
| `Staging` | Staging allocation or read fails. | `Ready` for `limit`/`invalid_argument`; `Poisoned` for an I/O-class failure. Existing frame bytes, pins, dirty marks and recency stay unchanged; no writeback occurs. |
| `WritingBack` | Write the old dirty frame via `PageFile::write`. | `Installing` on success. A write error propagates and preserves the victim's dirty marker and bytes. I/O-class failure poisons the pool and may already have changed the on-disk victim. |
| `Installing` | Swap the checked staging payload with the victim, install the id, set one pin, advance recency, clear dirty. | `Ready` with the new pin. The swap performs no allocation. The old frame buffer becomes staging and is never exposed through the new pin. |

**READ-02:** each vector holds at most one page of payload. Empty frames allocate
lazily. Once each frame and the staging slot own a page, subsequent misses reuse
that storage. The one-page staging bound includes the unswapped buffer after a
failed miss. Frame allocation plus staging remains bounded by the existing
64 MiB frame budget and one page.

**READ-03:** unlike writeback-before-read, a rejected miss cannot write or clean a
dirty victim. With external serialization and distinct record ids, a successful
miss still writes a dirty victim before exposing its replacement. The changed
ordering only concerns cache admission and writeback on a failing miss. It does
not synchronize writeback or alter explicit `flush()` order, on-disk data layout,
allocation publication, or recovery policy. External mutation, stale cache aliases,
and physical crash behavior are outside this model.

`PageFile` shares record checks between read modes, and `BufferPool::pin` reaches
dirty writeback only after `read_into` succeeds. Witnesses in
`tests/page_tests.cpp` check exact-size borrowed reads across
the supported geometries, preservation on rejected borrowed admission, failed
miss preservation of a dirty victim, healthy retry after a non-I/O rejection,
poisoning on corrupted requested pages, and exact results across repeated
eviction/reopen. Both read modes exercise sustained diagnostic allocation
failure after partial header and payload transfers. The healthy owned-buffer
failure is a control for the difference between rejection and poison. The
checks do not establish general allocation-failure coverage or physical durability.
