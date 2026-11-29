# Integrated native I/O and lifetime checks

The integration export started at `fc6fe3610fe4b1248f47fc7506186d3fe24a884e`.
It includes the native admission changes, controlled publication and worker
lifetime witnesses, and the v2 sync-coalescing baseline. Source hashes identify
the code and fixtures checked by this campaign. The earlier standalone record
retains its own source and result checksums.
[Integrated source hashes](SOURCE_SHA256SUMS) · [Standalone native admission](../native-io-admission-2026-11-29/README.md)

The native host was macOS 27.2.1 (26B131) arm64 using Apple Clang 21.0.0.
Build flags use C++23, fatal warnings, Debug and separate sanitizer
configurations. The ASan/UBSan build includes the optional SQLite comparison
and its linked reference tests. Both runs reuse the same scoped Ninja tree.

```sh
cmake -S "$source" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTING=ON -DGLIFISTORE_SQLITE_COMPARISON=ON \
  -DSQLite3_ROOT=/opt/homebrew/opt/sqlite -DGLIFISTORE_SANITIZERS=ON \
  -DCMAKE_CXX_COMPILER=/usr/bin/clang++
cmake --build "$build" --parallel 5
ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir "$build" --parallel 3 --output-on-failure --no-tests=error
cmake "-DBUILD_DIR=$build" -P "$source/scripts/verify-install.cmake"

cmake -S "$source" -B "$build" -DGLIFISTORE_SQLITE_COMPARISON=OFF \
  -DGLIFISTORE_SANITIZERS=OFF -DGLIFISTORE_THREAD_SANITIZER=ON
cmake --build "$build" --parallel 5 --target glifistore_race_checks
TSAN_OPTIONS=halt_on_error=1 ctest --test-dir "$build" -L '^concurrency$' \
  --output-on-failure --no-tests=error
```

All 45 native ASan/UBSan tests, six separate ThreadSanitizer tests and
the installed CMake consumer passed. The v2 matrix included 380 injected
errors and 304 process cuts, with 328 sampled transfer prefixes. The
file-point replay matched the complete-encode payload after an apply error.
The integrated C++23 inventory passed for 48 owned source files.

The isolated fault-enabled VFS executable uses the compiler invocation in the
standalone record. It exercises state and original-range admission before
fault dispatch. The normal CMake VFS test uses the ordinary backend definition.

- [Native ASan/UBSan](asan-tests.log)
- [V2 process cuts and recovery](fault-summary.log)
- [Fault-enabled VFS](vfs-instrumented.log)
- [Separate native ThreadSanitizer](tsan-tests.log)
- [Installed CMake consumer](install-consumer.log)
- [Pinned clang-format](format.log)

The publication fixtures step through the private acquisition operations and
verify subsequent public admission. The executor fixture exercises a throwing
callback, explicitly parked peers and then reuse of the worker pool. These
finite schedules support the reviewed ownership model. Native Windows runtime,
exhaustive weak-memory schedules and physical power-loss qualification remain open.
