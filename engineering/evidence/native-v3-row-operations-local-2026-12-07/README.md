# Native V3 keyed erasure and lazy row locators

Native Apple arm64, macOS 27.2.1 (26B131), Mac16,3, Apple Clang 21.0.0,
LLVM 23.1.6 and CMake 4.5.1. The
[primary erasure](../../../docs/spec/models/v3-primary-row-erasure.md) and
[row cursor](../../../docs/spec/models/v3-row-cursor.md) models define the
checked scope.

- A BIGINT primary-key erasure binds the index result to the original typed
  row, then prepares a directory tombstone, repaired index and successor
  catalog for one V3 WAL commit. A miss produces no write candidate.
- Sibling borrowing, cascading merge, root collapse and the final key
  use the existing page encodings. Tests include wrong RowId, alias and
  extent rejection. The original slot stays reachable from older roots.
- Commit and reopen preserve erasure, the last stable RowId, surviving
  values and the prior snapshot. A competing plan cannot publish after
  the catalog changes.
- The cursor retains one checked root epoch. It yields live locators in
  increasing RowId order, charges page and row visits separately and
  closes after its first error. Tests verify zero record-page reads
  during directory traversal.

The [catalog admission record](../native-v3-catalog-admission-local-2026-12-07/README.md)
covers the first verified source snapshot in this work. The SQL runtime
still uses V2. General SQL writes, the streaming executor, durable column
segments and reclamation remain separate integration gates.

## Native results

| Profile | Result |
| --- | --- |
| [Focused Release](release-tests.log) | 8 passed, including the native source formatting fixture |
| [ASan and UBSan](verify-tests.log) | 90 passed, including the independent SQL reference check |
| [Installed consumer](verify-consumer.log) | 1 passed |
| [ThreadSanitizer](races-tests.log) | 19 passed |
| [Static analysis](analyze-build.log) | All enabled targets passed after resuming the incremental build |

The analysis rerun adds a line-scoped suppression to the test that
deliberately calls `next()` on a moved-from cursor. That call checks
the documented closed state. The earlier runtime profiles exercised the
same code without the annotation.
[Tool version](analyze-tool-version.log),
[source hashes](SOURCE_SHA256SUMS) and [artifact hashes](SHA256SUMS).

## Reproduce

Use the [recorded toolchain and reference options](../native-v3-catalog-admission-local-2026-12-07/build-configuration.txt).

```sh
cmake --preset release
cmake --build --preset release --target glifistore_paged_row_cursor_tests \
  glifistore_paged_catalog_writer_tests glifistore_paged_catalog_writer_values_tests \
  glifistore_paged_catalog_reader_tests glifistore_paged_primary_index_tests \
  glifistore_paged_rows_tests glifistore_paged_row_update_tests
ctest --preset release -R '^paged_(row_cursor|catalog_writer|catalog_writer_values|catalog_reader|primary_index|rows|row_update)$'
scripts/dev.sh verify
scripts/dev.sh races
scripts/dev.sh analyze
```
