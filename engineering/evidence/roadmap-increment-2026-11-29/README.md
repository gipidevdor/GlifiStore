# macOS roadmap increment verification

The Debug build used macOS 27.2.1 (26B131) arm64, Apple Clang 21.0.0, C++23,
CMake 4.5.0, Ninja 1.13.2 and clang-format 21.1.8. The starting revision was
`9db2024`. The working tree also contained the concurrent snapshot fault
campaign. Source hashes identify the inputs of this increment.

## Results

- [ASan/UBSan](asan-tests.log) passed all 23 CTest checks.
- [ThreadSanitizer](tsan-tests.log) passed all four concurrency checks in a separate build configuration.
- [Installed package](install-consumer.log) passed the standalone consumer build and test.
- [Formatting](format.log) passed with the pinned version.

## Scope

- The SQL and engine suites exercise projected ORDER BY keys and aliases,
  descending order, NULL placement, groups, OFFSET/FETCH and work limits.
  The fixed-seed property suite checks 30 ordered windows against an independent
  integer model across row and column storage, consolidation and pinned snapshots.
- The CLI process test exercises autocommit, explicit commit and rollback, sticky
  errors, file reopen, exact and overlong input lines, CRLF, and a failed stdin read.
- The pager suite covers all four page sizes, caller-owned reads, dirty-frame
  preservation after failed staged reads, corruption, poisoning and reopen.
- The catalog suite checks exact encoded bytes for mixed storage and bounded
  truncation cases, including empty text, embedded NUL and a high-bit byte.

## Commands

Run from the repository root with one owned scratch build directory `build_dir`.

```sh
scripts/dev.sh format
scripts/dev.sh format-check
cmake -S . -B "$build_dir" -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTING=ON -DGLIFISTORE_SANITIZERS=ON
cmake --build "$build_dir" --parallel 3
"$build_dir/glifistore_assurance" . --write-generated
ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir "$build_dir" --output-on-failure --no-tests=error --timeout 60 -j 2
cmake -DBUILD_DIR="$build_dir" -P scripts/verify-install.cmake
cmake -S . -B "$build_dir" -DGLIFISTORE_SANITIZERS=OFF -DGLIFISTORE_THREAD_SANITIZER=ON
cmake --build "$build_dir" --target glifistore_race_checks --parallel 3
TSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir "$build_dir" -L concurrency --output-on-failure --no-tests=error --timeout 60
```

The campaign is scoped to the recorded local platform and input bounds. SQL
conformance, transactional pager integration, comprehensive allocation faults,
and physical durability remain open. Ordered results require bounded candidate
materialization before slicing. Equal sort keys leave relative row order
unspecified. Performance remains unmeasured for these changes.
