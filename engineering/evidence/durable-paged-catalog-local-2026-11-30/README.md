# Durable bounded paged catalog

Native Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0,
C++23, CMake 4.5.0 and Ninja. Debug tests use fatal ASan and UBSan, Metal and
the optional test-only SQL reference engine at version 3.54.1.
[Source hashes](SOURCE_SHA256SUMS)

An ordinary file opens and commits with its existing representation by
default. Opt-in bounded writing stores one eligible ROW table with a BIGINT
primary key in one metadata page, one typed record page and one index leaf.
The file's existing v2 WAL covers the entire transition. Reopen derives the
published tree from checked metadata and validates every row-to-leaf binding.

- The catalog suite verifies the exact three-page form, explicit bounded
  metadata, canonical round trip, record order, embedded-zero TEXT, invalid
  root or slot bindings, truncation and fallback when the layout does not fit.
- The engine suite verifies ordinary writing, opt-in conversion, projected
  point hits and misses, parameter direction, unsupported shape fallback,
  private and pinned snapshot visibility, duplicate rejection and a default
  reopen that continues writing the paged representation. Adding a second
  table returns to ordinary storage while a pinned reader retains its values.
- The fault suite stops before the WAL footer, during the first main page
  apply after complete WAL sync, and on returned partial main write. It
  verifies exact old or target bytes, idempotent reopen, retired WAL and
  matching SQL rows and point probes.

The model describes a single leaf and up to 256 source rows that fit the
record page. Mature page allocation, multi-level durable roots, incremental
paged writes and lazy open are separate work. The native fault suite models
software interruption and returned I/O outcomes.
[Operational model](../../../docs/spec/models/durable-paged-catalog.md) · [Decision](../../../docs/adr/0022-durable-paged-catalog.md)

The native suite passed 52 tests with fatal sanitizers. Scoped Clang-tidy,
the pinned formatting and documentation gates, and the installed consumer
also passed. [Source analysis](analyze.log) · [Formatting](format.log) · [Documentation](documentation.log)

## Reproduction

Configure a native Ninja Debug build with sanitizers and experimental Metal
enabled. Set `GLIFISTORE_TEST_DIRECTORY` to a private scratch directory and
use the selected local SQL reference build when reproducing the full suite.

```sh
ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir build --parallel 3 --output-on-failure
cmake -DBUILD_DIR=build -P scripts/verify-install.cmake
```

[Native sanitizer tests](asan-tests.log) · [Fault outcome witness](fault-witness.log) · [Installed consumer](install-consumer.log)
