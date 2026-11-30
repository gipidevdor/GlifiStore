# Native memory primary-key UPDATE verification

- Baseline revision `95a3ac0f411a7e98f1c126982a23f8b9feb0c821`.
- Host Apple M4 arm64, macOS 27.2.1 (26B131), 16 GiB, Apple Clang 21.0.0 (clang-2100.4.1.1), CMake 4.5.0, Ninja 1.13.2 and the pinned clang-format 21.1.8.
- Authority [ADR 0033](../../../docs/adr/0033-memory-primary-key-update.md) and [transaction model](../../../docs/spec/models/memory-point-update-transactions.md).

The Release checks passed on the memory point, ownership and compact row
integration sources. The checks exercised exact SQL binding, statement
failure and affected counts, snapshots of old and new values, disjoint
size-changing TEXT commits, ordinary statement fallback, and copy-on-write
across group boundaries. The same run exercised ordinary persisted point
commits. The optional RSS benchmark target compiled with the contiguous
cell API.

- [Release results](ctest-release.log)
- [Optional target build](optional-target.log)

## Native verification

The Release profile used the official comparator and the Homebrew reference
library 3.54.1. It passed six selected tests. The full Debug profile with
ASan and UBSan, differential reference fixtures, and Metal API validation
passed 75 tests. The suite passed on the benchmarked compact-row sources and
again with the concurrent schema-sharing integration. The installed package
and standalone consumer passed on the benchmarked sources. The integrated
ThreadSanitizer profile passed all 11 tests selected by its concurrency label
and required setup.

The integration checkout starts at the stated baseline with the file hashes
in [tested source](tested-source.sha256). The linked Release log and installed
consumer log refer to the earlier benchmarked revision of those sources. The
full sanitizer and concurrency logs refer to the tested-source manifest.
Later work on log preparation is outside this verification.

- [ASan and UBSan](ctest-asan-ubsan.log)
- [ThreadSanitizer](ctest-tsan.log)
- [Installed package and consumer](install-smoke.log)

The native CMake build used the repository formatter. The full suite enabled
`GLIFISTORE_SANITIZERS`, `GLIFISTORE_EXPERIMENTAL_METAL`, the differential
reference fixtures and the comparator.

```sh
ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  MTL_DEBUG_LAYER=1 ctest --test-dir build --output-on-failure --parallel 5
cmake -DBUILD_DIR=build -P scripts/verify-install.cmake
```

ThreadSanitizer was a separate profile with `GLIFISTORE_THREAD_SANITIZER=ON`
and the other sanitizer, reference, comparator and experimental options off.

```sh
cmake --build build --target glifistore_race_checks --parallel 7
TSAN_OPTIONS=halt_on_error=1 ctest --test-dir build -L '^concurrency$' --output-on-failure --parallel 2
```

The separate scoped analysis profile used Homebrew clang-tidy 23.1.5 with
`GLIFISTORE_STATIC_ANALYSIS=ON` and both sanitizers disabled.
`cmake --build build --target glifistore_static_checks --parallel 7` passed,
including the scoped C++23 policy.

- [Scoped analysis build](static-build.log)

## Direct integer lookup and inline edit refinement

A strictly ordered BIGINT owner checks consecutive keys via endpoint
distance. Engine tests cover hits at the signed bounds and across zero,
far misses and an ascending append that introduces a gap. The point plan
stores one replacement cell inline and owns multiple replacement values
before installing them. SQL tests cover the existing token, expression and
diagnostic behavior after bounding short-statement parser allocations.
Commit checks admit the identical immutable snapshot owner directly and
validate all observed tables against any successor owner.

The paired Release observations use the same source baseline on both sides
with only the isolated refinement applied to the candidate. A native
single-engine probe also records the lifetime process peak after fixture
setup, repeated updates and verification. These local observations are
outside the accepted benchmark registry. The separate integrated native
checks include the concurrently developed sectioned delta path, compact
BIGINT rows without primary keys, and snapshot log preparation.

The isolated Release profile passed seven selected tests. The integrated
Debug suite passed 75 tests with ASan and UBSan, and the separate integrated
ThreadSanitizer concurrency profile passed 11 tests. The optional RSS
benchmark target built on the integrated source, and installed-consumer
verification passed on the isolated source. The toolchain and fixture
options are the native profiles described above.

- [Refinement Release checks](refinement-release.log)
- [Integrated ASan and UBSan](refinement-asan-ubsan.log)
- [Integrated ThreadSanitizer](refinement-tsan.log)
- [Integrated runtime source hashes](refinement-source.sha256)
