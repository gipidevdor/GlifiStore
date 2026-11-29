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
cmake -S . -B "$build_dir" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
  -DGLIFISTORE_SANITIZERS=OFF -DGLIFISTORE_THREAD_SANITIZER=OFF -DGLIFISTORE_BENCHMARKS=ON
cmake --build "$build_dir" --target glifistore_parallel_benchmark --parallel 3
"$build_dir/glifistore_parallel_benchmark" 5 > parallel-engine.csv
```

The benchmark uses one caller and four configured participants. Its SELECT pairs
reuse the same databases after warmup. Consolidation measures a first explicit
call on fresh in-memory fixtures and includes any worker startup and in-memory
commit. Setup and exact row verification are outside timings. See the
[benchmark model](../../../docs/spec/models/parallel-engine-benchmark.md).

## Native measurements

Medians are from five alternating pairs in an uninstrumented Release build on an
Apple M4. The table rounds to the nearest microsecond. Raw values are in
[parallel-engine.csv](parallel-engine.csv).

| Workload | Reference median | Opt-in median | Change in median |
| --- | ---: | ---: | ---: |
| SELECT, 4,096 base rows and 17 delta rows | 0.772 ms | 0.658 ms | −14.8% |
| SELECT, 16,384 base rows and 17 delta rows | 3.104 ms | 2.721 ms | −12.4% |
| First consolidation, 8 one-column tables × 1,024 rows | 0.920 ms | 0.938 ms | +2.0% |
| First consolidation, 8 one-column tables × 4,096 rows | 3.904 ms | 4.034 ms | +3.3% |

The SELECT measurements use warm workers. The reference and opt-in consolidation
calls begin with fresh handles, and the opt-in case includes worker startup. These
results are specific to the fixtures and hardware. Both options remain explicit
while broader workload measurements and default tuning are open.
