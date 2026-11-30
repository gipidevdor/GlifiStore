# V3 file foundation on macOS arm64

Apple M4, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0, C++23,
CMake 4.5.0 and Ninja 1.13.2. The native Debug profile uses fatal ASan/UBSan,
experimental Metal, and an optional SQL reference engine for test fixtures.
[Source hashes](SOURCE_SHA256SUMS)

| Witness | Observed property |
| --- | --- |
| `v3_wire` | Independent golden bytes and checksums cover anchors, page envelopes, RootSet and WAL records. Invalid offsets, references, sizes, checksums and reserved fields reject. |
| `v3_storage` | Create, immediate commit and reopen preserve exact fixture bytes. Creation preserves an existing main, missing sidecar and a caller-owned staging name, and admits a 220-byte basename. A second open returns `busy`. Clean open checks the immediate catalog root. Damage outside that boundary is reported on first page access, preserving the caller's output. |
| `v3_storage` | Short or pre-footer WALs with stable anchors recover the exact base. Complete archives restore the exact target from interrupted data and anchor states. Malformed archives, unsupported reuse, allocator metadata in redo, and over-quota admission preserve both files. |
| `v3_fault` | Fifteen native VFS write, sync and truncate cuts leave exact old or target bytes after reopen. They include all four commit sync calls and torn WAL, page and anchor writes. A returned armed failure poisons the original owner, which rejects reads and retry. |

The replay bound comes from fixed-size header, frame and page buffers and
binary search for immediate target roots. Fault injection covers returned
errors in the commit protocol. Initial namespace publication and directory
sync have successful-path witnesses. Physical power-loss durability, allocator
trees and reuse, catalog role payloads, SQL migration, and above-RAM measurements
remain open. [Operational model](../../../docs/spec/models/v3-file-foundation.md) · [Decision](../../../docs/adr/0024-final-paged-htap.md)

All 55 native tests passed. The installed-package consumer, scoped Clang-tidy
analysis, pinned formatting, and documentation inventory also passed.
[Native sanitizer suite](asan-tests.log) · [Native failure witness](fault-witness.log) · [Installed consumer](install-consumer.log) · [Source analysis](analyze.log) · [Formatting](format.log) · [Documentation](documentation.log)

## Reproduction

Configure a native Ninja Debug build with sanitizers and experimental Metal.
Enable the optional SQL reference engine for the full suite and set
`GLIFISTORE_TEST_DIRECTORY` to a private scratch directory.

```sh
ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir build --parallel 3 --output-on-failure
cmake -DBUILD_DIR=build -P scripts/verify-install.cmake
```
