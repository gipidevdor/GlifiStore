# Current snapshot format admission

The scoped source started at `84ce24388977f22d060583578a6e7bd6a17f0e23`
with the [ADR 0012](../../../docs/adr/0012-current-snapshot-format-only.md)
implementation and storage regressions. [Source hashes](SOURCE_SHA256SUMS) identify
the changed native sources.

The storage regression first ran against the earlier implementation. It failed
because the older signature in one slot prevented admission of a valid v2 peer.
The revised implementation recovered the expected generation and payload from
that v2 root. When both roots contained the older signature, open rejected the
main and preserved the existing sidecar byte-for-byte or left it absent. The
tests also checked a header-sized foreign WAL beside an admitted v2 main.
[Regression before the change](before.log)

The native macOS 27.2.1 (26B131) arm64 build used Apple Clang 21.0.0, Debug C++23,
ASan, UBSan, CMake 4.5.0 and Ninja. The commands below used separate scratch
directories for source, build and test data. Environment variables
`ASAN_OPTIONS=halt_on_error=1`, `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`
and `GLIFISTORE_TEST_DIRECTORY` applied to test invocations.

```sh
cmake -S "$source" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTING=ON -DGLIFISTORE_SANITIZERS=ON -DCMAKE_CXX_COMPILER=/usr/bin/clang++
cmake --build "$build" --parallel 5 --target glifistore_storage_tests
ctest --test-dir "$build" -R '^storage$' --output-on-failure
cmake --build "$build" --parallel 5
ctest --test-dir "$build" --parallel 2 --output-on-failure --no-tests=error
cmake "-DBUILD_DIR=$build" -P "$source/scripts/verify-install.cmake"
```

- The pinned clang-format write and check modes passed for 60 native sources.
  [Formatting](format.log)
- All 26 tests passed with ASan/UBSan. [Native suite](asan-tests.log)
- The fault suite passed 392 injected errors and 310 process cuts, including
  328 sampled-prefix cases. [Fault campaign](fault-summary.log)
- The installed CMake package's standalone consumer built and passed.
  [Installed consumer](install-consumer.log)

The evidence is scoped to the recorded native campaign. Physical durability and
compatibility policy after the milestone remain open.
