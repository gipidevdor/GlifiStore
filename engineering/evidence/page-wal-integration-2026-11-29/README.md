# Incremental page WAL integration check

The native check integrated the WAL v2, macOS full-sync, and file-pair fuzz
sources with the published `919fb9a` engine. A scoped export of the prospective
commit was built in an isolated scratch directory. The source digest list records
the engine, storage and verification inputs. The earlier frozen-source evidence
retains its own source identity and test scope.
[Integrated sources](SOURCE_SHA256SUMS) · [Frozen campaign](../page-wal-v2-local-2026-11-29/README.md)

- The native Debug suite passed all 26 tests with ASan/UBSan, including storage
  and recovery, VFS, and macOS synchronization. The three optional benchmark
  targets compiled. [Tests](asan-tests.log) · [Build](build-asan.log)
- Five focused tests passed with ThreadSanitizer in a separate configuration.
  The installed CMake consumer built and passed its test.
  [ThreadSanitizer](tsan-tests.log) · [Installed consumer](install-consumer.log)
- The pinned clang-format write and check modes passed on the scoped export.
  [Formatting](format.log)

The historical fuzz, coverage, and latency campaigns belong to the frozen tree.
The integration check adds native runtime evidence for the delivered combination.
Power-loss qualification and automatic v1 migration remain open. Recognizable v1
files return `unsupported` and retain their original bytes.
