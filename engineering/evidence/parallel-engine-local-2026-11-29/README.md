# Shared engine worker pool verification on macOS

Starting revision `915e559`. The workload uses the native macOS arm64 target
and the portable C++23 executor. See the [platform record](environment.log) and
[source hashes](SOURCE_SHA256SUMS).

## Functional and concurrency checks

- ASan/UBSan passed 25 checks. ThreadSanitizer passed five focused checks.
  The installed package passed its C++ consumer test.
  [ASan/UBSan](asan-tests.log) · [ThreadSanitizer](tsan-tests.log) ·
  [Installed consumer](install-consumer.log)
- The usual SQL entry points compare serial and opt-in rows, numeric results,
  ordering, paging, and error diagnostics for mixed column and delta snapshots.
  The file-mode fixture enables both options, checks complete results after reopen,
  and retains owning results after the originating transaction ends.
- The internal catalog test witnesses creation of the lazy pool, threshold and
  zero-FETCH bypass, and serial fallback while a latch holds another batch.
- Consolidation compares per-table, serial and catalog-wide modes, including
  one-column tables, preserved older snapshots, and complete results from
  concurrent calls competing to publish a generation.

## Reproduction

Use a single owned build directory `build_dir` throughout.

```sh
scripts/dev.sh format
scripts/dev.sh format-check
cmake -S . -B "$build_dir" -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTING=ON -DGLIFISTORE_SANITIZERS=ON \
  -DGLIFISTORE_THREAD_SANITIZER=OFF -DGLIFISTORE_BENCHMARKS=OFF
cmake --build "$build_dir" --parallel 3
"$build_dir/glifistore_assurance" . --write-generated
GLIFISTORE_TEST_DIRECTORY="$build_dir/data" ASAN_OPTIONS=halt_on_error=1 \
  UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir "$build_dir" --output-on-failure --no-tests=error --timeout 75 -j 2
cmake -DBUILD_DIR="$build_dir" -P scripts/verify-install.cmake
cmake -S . -B "$build_dir" -DCMAKE_BUILD_TYPE=Debug \
  -DGLIFISTORE_SANITIZERS=OFF -DGLIFISTORE_THREAD_SANITIZER=ON
cmake --build "$build_dir" --target glifistore_race_checks glifistore_catalog_tests --parallel 3
GLIFISTORE_TEST_DIRECTORY="$build_dir/data" TSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir "$build_dir" \
  -R '^(engine|catalog|concurrency|publication|parallel)$' \
  --output-on-failure --no-tests=error --timeout 75
```

## Historical benchmark

The two-campaign retention policy removes this older benchmark's outputs from
the current tree. The [original report and benchmark commands](https://github.com/gipidevdor/GlifiStore/blob/942170a/engineering/evidence/parallel-engine-local-2026-11-29/README.md)
and [raw samples](https://github.com/gipidevdor/GlifiStore/blob/942170a/engineering/evidence/parallel-engine-local-2026-11-29/parallel-engine.csv)
remain in Git history. They describe the recorded source and host; they are not
current retained performance measurements. Both parallel options remain explicit
while broader workload measurements and default tuning are open. The functional
and concurrency evidence above remains retained.
