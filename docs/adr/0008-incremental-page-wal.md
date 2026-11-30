# ADR 0008: incremental fixed-page redo persistence

- Status: accepted; implemented and exercised by a bounded local macOS campaign
- Date: 2026-11-29
- Requirements: GFS-STORAGE-001, GFS-MACOS-001, GFS-CPP-POLICY-001
- Prior contract: [incremental page WAL model](../spec/models/incremental-page-wal.md)
- Wire contract: [snapshot container v2](../spec/storage-v2.md)
- Supersedes: the active whole-payload append protocol in
  [storage v1](../spec/storage-v1.md); historical v1 evidence remains scoped to v1
- Amendment: [ADR 0012](0012-current-snapshot-format-only.md) supersedes the v1
  recognition rule recorded below.
- Amendment: [ADR 0017](0017-v2-main-sync-coalescing.md) supersedes the
  original main publication ordering.
- Amendment: [ADR 0025](0025-v2-wal-namespace-admission.md) binds the WAL
  namespace on every open.
- Verified source: `54b5bbdc78adc8ba04bdbf7135ca17991240a1f7`
- Evidence: [page-WAL v2 local campaign](../../engineering/evidence/page-wal-v2-local-2026-11-29/README.md)

The prior model and wire contract preceded implementation. This result annotation
is a separate documentation update after the immutable verification source
commit; it is not part of that commit's tested source tree. **[I]** below means
implemented behavior and bounded evidence, not a correctness proof.

## Problem and decision

The v1 container appended the entire encoded catalog to the main file and wrote
the same full payload to its WAL for every commit. A fixed-width update therefore
wrote data proportional to the complete catalog and grew the main file on every
commit. Version 2 replaces that persistence path.

**[I]** Preserve the `SnapshotFile` payload API and the single SQL catalog, but use
an explicitly incompatible container version 2. The main file has two mirrored
16 KiB superblocks followed by fixed-address 16 KiB logical payload pages. A
separate redo WAL contains complete after-images of changed pages only. Every
new logical page has an image even when its bytes are all zero: stale physical
tail bytes must never be reused as newly visible data. The last page is padded
with canonical zero bytes. Shrinking changes the logical length and retains the
bounded physical high-water tail for reuse; it does not truncate the main file.

Before touching the WAL, prepare the next owned payload, page comparison and
bounded frame metadata. Commit writes and synchronizes a complete WAL before
changing any main-file page. It applies changed pages, synchronizes the main
file, publishes and synchronizes each superblock, and finally empties and
synchronizes the WAL before publishing the cached snapshot and acknowledging.
Post-arm errors poison the handle and return `indeterminate`.

Recovery must classify the WAL **before** checking the selected root's payload
extent or checksum. During interrupted in-place application, the old descriptor
may refer to pages already containing new bytes. A complete WAL is first fully
validated, then overlaid on the unchanged main pages in a private target buffer.
The complete target payload checksum must match before any replay write.
Recovery accepts only a root matching the WAL's base descriptor or its target
descriptor, replays idempotently, publishes both target roots, and retires the
WAL. Unknown, skipped, stale or divergent complete transactions fail closed.

Recognizable version 1 main files return `unsupported` before opening, creating,
or modifying their WAL. No automatic migration, deletion or reinterpretation is
permitted in this scope. The prototype format remains unstable. Existing user
files must be retained; a migration/export facility needs its own contract.

## Why this boundary

The engine already retains immutable SQL snapshots in owned memory and holds one
exclusive native file owner. Active readers therefore do not depend on old disk
page versions. Redo recovery is sufficient for this boundary without introducing
a second transactional authority or an on-disk multiversion page allocator.

An append-only copy-on-write alternative preserves the previous disk root, but
needs a page mapping with incremental updates. Rewriting a flat full-catalog page
manifest would merely relocate the scaling problem; a persistent mapping tree
and reclamation protocol are larger changes. They remain possible future work.

## Consequences and explicit limits

- Main data writes and WAL after-images scale with the number of changed logical
  pages, plus constant superblock and WAL metadata work. The recorded raw
  fixed-size update witnesses change one page at 64 KiB, 1 MiB and 4 MiB; the
  recorded SQL update of an integer in a catalog containing 4 MiB of text changes
  two pages. These are bounded workload observations.
- Catalog encoding, page comparison and complete payload checksums remain
  `O(payload bytes)` CPU work, and the API retains a complete payload in memory.
  Variable-length modifications can shift subsequent encoded bytes and dirty
  many pages. This is not yet a record-oriented incremental SQL storage engine.
- Main files produced by normal v2 creation and writes need at most two
  superblocks plus the maximum 64 MiB payload, exactly 67,141,632 bytes; the
  defensive physical admission limit remains 1 GiB. An admitted pre-existing
  larger tail is not shortened by this protocol. Retained tail pages are
  invisible beyond the selected logical length. No secure erasure or space
  reclamation is promised.
- A committed redo WAL is necessary while pages or roots are being replaced.
  The previous root alone cannot recover the previous payload after replay starts.
  CRC32C detects accidental damage; it does not authenticate adversarial bytes.
- Native synchronization success and bounded process-interruption tests are
  evidence about their declared environment. They do not qualify physical power
  loss, firmware caches, every filesystem, every syscall failure or all crashes.
- The standalone pager/buffer pool is still separate from SQL persistence. This
  change does not implement B+Tree indexes, disk column segments, per-record MVCC,
  background consolidation or a complete HTAP engine.

## Implemented verification and open obligations

**[I]** Independent v2 byte fixtures exercise changed/unchanged/new/zero/shrunk/
empty pages, extent and generation limits, both root states, damaged complete
WAL frames, footer binding, padding, identity and page-ID ordering. Recognizable
v1 main files and their existing WAL remain byte-for-byte unchanged on rejection;
an absent WAL is not created. Sparse recovery repairs already changed main bytes
and an unaligned extending prefix before checking the old checkpoint payload.
Unrepairable tails and reconstructed-target checksum failures reject before
replay mutation.

The source-linked local campaign reports 26 passing ASan/UBSan tests and a passing
installed consumer; 702 injected interruption/error cases comprise 392 returned
errors and 310 process exits, with 328 sampled-prefix cases included in that
total. Sixteen scoped analyzer checks and five TSan cases passed; 19 coverage
reports are retained without a completeness claim. Request-byte witnesses show
zero main-file growth for the selected fixed-width updates. Full-file corruption
fuzzing has its own [bounded contract](../spec/models/snapshot-file-fuzz.md);
its final campaign result is recorded separately in the evidence package.

**[P]** Universal refinement, physical power loss, complete syscall/ENOSPC/EINTR/
allocation exhaustion, all storage devices/filesystems and exhaustive corruption
remain unqualified. Passing campaigns do not discharge these obligations.
