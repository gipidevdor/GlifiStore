# Native verification of paged storage components

Implementation revision `4b08089f301183770d5c56fbad8949c2b9d4249c`. Tested from the committed tree with the
scoped changes and the current documentation policy. Apple M4, macOS 27.2.1
(26B131) arm64, APFS, Apple Clang 21.0.0, C++23, CMake 4.5.0, Ninja and
clang-format 21.1.8. Source hashes identify the exact implementation and tests.
[Source hashes](SOURCE_SHA256SUMS)

## Component checks

| Component | Native witness |
| --- | --- |
| Same-extent page images | Complete checkpoint bytes, CRC and padding equal the full encoder for three differing images, including a partial final page. Stale generations, bad buffers and malformed batches preserve prior data. |
| Existing WAL | A separate two-image fixture writes two complete main data pages and two WAL frames, with no file growth. An unchanged image advances generation with zero frames. A returned write error and a process cut after nine transferred main bytes both recover the exact target. |
| Index and records through v2 | One bounded fixture commits a replacement leaf, branch and row-record page together. After reopen the old root reaches only the matching prior records. The new root also reaches the new slot. Stale generations and a partially present child reject. |
| Recursive insertion plan | The Foundation test fills 25 leaves, five inner branches and a root, then forces propagation through two branches and root growth. It compares old page bytes and both roots with an ordered oracle after reopen. |
| Stable record slots | The row-record suite checks all four page geometries, 1,200 operations against an independent oracle, 1,021 tombstones, exact bytes, rejection preservation and Foundation pager reopen. |
| BIGINT column blocks | An independent bit writer reproduces all 65 widths. A scalar oracle covers nullable range selection and exact decoding, including signed extremes. Malformed or noncanonical blocks reject. |

The same-extent failure witnesses supplement the existing matrix of 380
returned errors, 304 process cuts and 328 sampled transfer prefixes. Sync and
write counts describe requests at the native boundary. The tests observe
process interruption and do not qualify power-loss durability.

## Reproduction

Both sanitizer configurations reused one native build tree. Start with the
Debug flags below and enable the optional reference tests as described in the
repository. The native guard adds a pinned formatting check to filtered CTest
runs. [Reference test setup](../../../docs/development/reference-comparison.md)

```sh
cmake -S "$source" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_COMPILER=/usr/bin/clang++ -DBUILD_TESTING=ON \
  -DGLIFISTORE_SANITIZERS=ON
cmake --build "$build" --parallel 6
ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  GLIFISTORE_TEST_DIRECTORY="$scratch" \
  ctest --test-dir "$build" --parallel 4 --output-on-failure --no-tests=error
cmake "-DBUILD_DIR=$build" -P "$source/scripts/verify-install.cmake"
```

Reconfigure with ASan/UBSan and the optional reference tests disabled and
`-DGLIFISTORE_THREAD_SANITIZER=ON`. Build `glifistore_race_checks` and run
`ctest --test-dir "$build" -L '^concurrency$' --output-on-failure --no-tests=error`
with `TSAN_OPTIONS=halt_on_error=1`. Run `scripts/dev.sh format`,
`scripts/dev.sh format-check` and `cmake -P scripts/check-documentation.cmake`
from the scoped source tree.

All 51 ASan/UBSan tests, six TSan concurrency tests, the TSan formatting
fixture and the installed CMake consumer passed. The C++23 source policy
checked 62 owned native sources.

- [ASan/UBSan](asan-tests.log)
- [TSan and format fixture](tsan-tests.log)
- [Storage witnesses](storage-witnesses.log)
- [Installed consumer](install-consumer.log)
- [Pinned formatting](format.log)
- [Documentation policy](documentation.log)
- [C++23 policy](cpp23-policy.log)

The SQL catalog still owns and decodes a complete v2 payload. Integration
of SQL rows and indexes, durable index root publication, page allocation
and retirement, lazy reopen and compressed SQL segment placement remain open.
