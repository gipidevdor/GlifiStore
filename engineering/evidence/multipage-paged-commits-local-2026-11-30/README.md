# Multiple record pages and sparse WAL commits

Native Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0,
C++23, CMake 4.5.0 and Ninja. The native Debug build uses fatal ASan/UBSan,
experimental Metal and the optional test-only SQL reference engine at version
3.54.1. [Source hashes](SOURCE_SHA256SUMS)

- Catalog tests preserve the ordinary and original three-page formats. The
  extended catalog stores up to eight full record pages in insertion order.
  The decoder checks exact size, metadata, greedy page boundaries and every
  key-to-slot binding. The bounded leaf follows the record pages.
- Planner tests compare complete payload bytes from sparse after-images and
  independent full encoding. Same-page edits share one image and cross-page
  edits retain the leaf. A signed-zero change preserves the new DOUBLE bits.
  Changes in row identity, count, schema or byte length request complete
  encoding, as does exceeding the bounded change count.
- SQL tests grow from three to four record pages, reopen with the relocated
  root and verify older and private transaction views. Point queries reach
  records on distinct pages.
- The fault fixture changes two separated record pages in one transaction.
  The native trace has exactly three WAL frames and three data-page writes,
  covering the metadata and both records. The independent target patches
  only the dual generations and the two BIGINT fields at their checked slot
  offsets. Unaffected records and the index leaf retain all bytes. A cut
  before the footer recovers the exact old payload. A torn or returned
  failure late in main-file apply recovers the exact target and retires the
  WAL. Reopened full and indexed SQL values match the oracle.

The scope is an opt-in single table and single leaf. Multi-level durable
trees, page recycling, variable-size sparse updates and lazy open remain
separate work. The fault witnesses observe native software interruption and
returned I/O outcomes. [Operational model](../../../docs/spec/models/multipage-paged-commits.md) · [Decision](../../../docs/adr/0023-multipage-paged-commits.md)

The native suite passed 52 tests with fatal sanitizers. Scoped Clang-tidy,
the pinned formatter and documentation checks, and the installed consumer
also passed. [Source analysis](analyze.log) · [Formatting](format.log) · [Documentation](documentation.log)

## Reproduction

Configure a native Ninja Debug build with sanitizers and experimental Metal.
Enable the local reference engine for the full suite and set
`GLIFISTORE_TEST_DIRECTORY` to a private scratch directory.

```sh
ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir build --parallel 3 --output-on-failure
cmake -DBUILD_DIR=build -P scripts/verify-install.cmake
```

[Native sanitizer suite](asan-tests.log) · [Native write and recovery witness](fault-witness.log) · [Installed consumer](install-consumer.log)
