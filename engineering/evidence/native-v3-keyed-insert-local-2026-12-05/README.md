# Native v3 keyed insert preparation

Native Apple M4, arm64, macOS 27.2.1 (26B131), SDK 27.2 and Apple Clang
21.0.0 in C++23 mode. This evidence covers the internal v3 insert plan and
the existing file publication boundary.

- The row directory appends a monotone RowId, copies the affected path and
  grows its root on split. It validates fresh destinations and inherited
  links and preserves every page still reachable from the old root.
- The BIGINT primary index maintains signed ordering, rejects duplicates
  and copies or splits only the routed path. The destination pool bounds
  all after-images before encoding. Tests compare successors to exact keys
  and keep the old index readable.
- The catalog plan binds both successors and the next RowId in one new
  descriptor. The composed witness publishes the row and both roots through
  one existing WAL commit. Reopen verifies the original and new rows and
  the old snapshot. Invalid destinations fail before reading catalog pages.

[Directory model](../../../docs/spec/models/v3-row-directory-append.md) ·
[Index model](../../../docs/spec/models/v3-primary-index-insert.md) ·
[Catalog model](../../../docs/spec/models/paged-catalog-row-revision.md#one-primary-key-insertion-i)

The capacity floor applies to default SQL calls. Its acceptance still
requires integrated SQL admission, bounded batch insertion, retirement and
streaming reads, then measurements at the requested scale.
[Capacity specification](../../../docs/spec/capacity-performance-targets.md#capacity-acceptance)

## Native checks

- 87 of 87 CTest entries passed in the ASan/UBSan profile.
  The installed-package consumer passed.
- 13 of 13 CTest entries passed in the ThreadSanitizer profile. A separate
  ThreadSanitizer run passed all three paged insert suites and their format
  fixture.

[ASan/UBSan](verify-tests.log) · [Installed consumer](verify-consumer.log) ·
[ThreadSanitizer](races-tests.log) · [Focused paged suites](races-keyed-insert.log) ·
[Source digests](SOURCE_SHA256SUMS) · [Artifact digests](SHA256SUMS)
