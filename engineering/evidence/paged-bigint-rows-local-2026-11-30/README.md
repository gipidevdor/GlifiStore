# Typed BIGINT point rows in snapshot v2

Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0, C++23,
CMake 4.5.0 and Ninja. The native Debug build uses ASan and UBSan with fatal
errors, the optional test-only SQL reference at version 3.54.1, and Metal
enabled. [Source hashes](SOURCE_SHA256SUMS)

- The inline record codec produced an independent 45-byte golden and the
  exact delta-row suffix of the catalog encoder. Decoding preserved signed
  extrema, DOUBLE bits, TEXT with embedded zero, BOOLEAN and NULL. Checked
  rejections cover schema, truncated and trailing data, invalid values and
  byte capacity. [Typed codec model](../../../docs/spec/models/typed-row-record.md)
- The snapshot planner produced the same replacement bytes as the independent
  Foundation-pinned path on a 16 KiB leaf split. It rejected stale generations,
  invalid reservations, incomplete pages and duplicate keys. Reopen retained
  both the previous path and the installed replacement. [Planner model](../../../docs/spec/models/index-insert-planning.md)
- The typed row fixture indexed two record pages and prepared a third row with
  a private replacement record image, leaf and parent. The same-extent WAL
  installed the three sorted images. After reopen the full payload equalled
  the original payload with exactly those images replaced. Both roots returned
  the old values, and the next root reached the new row. Malformed locators,
  wrong page type, retired slots, mismatched keys, oversize records and stale
  requests were rejected. Returned TEXT remained valid after closing the file.
  [Composition model](../../../docs/spec/models/paged-bigint-rows.md)

The fixture uses the existing v2 commit and reopen authority. The caller
supplies the root and schema. Durable root ownership, page allocation and
retirement, overflow records, lazy open and SQL routing remain open.
[Decision](../../../docs/adr/0021-typed-paged-row-components.md)

All 52 native sanitizer tests and the standalone installed consumer passed.
The changed runtime translation units passed scoped Clang-tidy analysis.
[Source analysis](analyze.log) · [Pinned formatting](format.log) · [Native configuration](configure.log)

## Reproduction

Configure a native Ninja Debug build with `GLIFISTORE_SANITIZERS=ON`,
`GLIFISTORE_EXPERIMENTAL_METAL=ON` and the optional local reference engine.
Build all native targets. Set `GLIFISTORE_TEST_DIRECTORY` to a private scratch
directory. Run the focused cases or the full suite with fatal sanitizer settings.

```sh
ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir build -R '^(catalog|index_insert|index_branch)$' --output-on-failure
ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir build --parallel 3 --output-on-failure
cmake -DBUILD_DIR=build -P scripts/verify-install.cmake
```

[Focused native tests](focused-tests.log) · [Full sanitizer suite](asan-tests.log) · [Installed consumer](install-consumer.log)
