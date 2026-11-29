# Fixed-width v2 point UPDATE

The baseline engine was `fefd7fd1ad67874c4bb2eb49b9d8ae3da8e4f9dc` and
the optimized source was `1cbde2d38b59eb5e29f00a00e1084349aeae0c00`. The two builds used the same point
workload and SQLite library. Source hashes cover the implementation, workload
and regression suite. [Source hashes](SOURCE_SHA256SUMS)

## Historical paired native measurements

The benchmark results are preserved at their publication revision. [Archived files](https://github.com/gipidevdor/GlifiStore/tree/4b10974a105732bb0248c6c1b53dd476e1778107/engineering/evidence/fixed-width-point-local-2026-11-29)

Apple M4, macOS 27.2.1 (26B131), Apple Clang 21.0.0, APFS, CMake 4.5.0, Ninja
1.13.2 and SQLite 3.54.1. Both builds used native C++23 Release
`-O3 -DNDEBUG` with the optional SQLite comparison executable. The baseline
build used the committed baseline engine and the new benchmark source.
The optimized build used the same benchmark source and the fixed-width engine.

```sh
cmake -S "$source" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER=/usr/bin/clang++ -DBUILD_TESTING=OFF \
  -DGLIFISTORE_SQLITE_COMPARISON=ON -DSQLite3_ROOT=/opt/homebrew/opt/sqlite
cmake --build "$build" --parallel 5 --target glifistore_sqlite_comparison
/usr/bin/time -l "$build/glifistore_sqlite_comparison" --workload point-update \
  --rows "$rows" --samples 5 --mode file --directory "$scratch"
```

Six fresh processes supplied five engine pairs each. The three row counts were
1,000, 10,000 and 50,000. The benchmark seeded increasing integer keys and measured one
parameterized update of key 1. It timed transaction begin and execution
together, then commit separately. SQLite ran a measured explicit TRUNCATE
checkpoint after commit with auto-checkpoint disabled. It used WAL,
`synchronous=FULL`, `fullfsync=ON` and `checkpoint_fullfsync=ON`, verified
by readback. Each sample checked every row after closing and reopening both
engines. File samples reported empty WAL after the measured checkpoint
boundary. [Summary](https://github.com/gipidevdor/GlifiStore/blob/4b10974a105732bb0248c6c1b53dd476e1778107/engineering/evidence/fixed-width-point-local-2026-11-29/performance-summary.json) · [50,000-row baseline](https://github.com/gipidevdor/GlifiStore/blob/4b10974a105732bb0248c6c1b53dd476e1778107/engineering/evidence/fixed-width-point-local-2026-11-29/baseline-50000.jsonl) · [50,000-row optimized](https://github.com/gipidevdor/GlifiStore/blob/4b10974a105732bb0248c6c1b53dd476e1778107/engineering/evidence/fixed-width-point-local-2026-11-29/optimized-50000.jsonl)

| Rows | GlifiStore prepare before → after (ms) | GlifiStore commit before → after (ms) | SQLite commit + checkpoint (ms) |
| ---: | ---: | ---: | ---: |
| 1,000 | 0.318 → 0.044 | 19.718 → 18.928 | 13.924 |
| 10,000 | 2.323 → 0.239 | 20.836 → 19.909 | 11.968 |
| 50,000 | 12.372 → 1.185 | 25.253 → 19.738 | 11.947 |

The separately reported SQLite commit leaves its WAL available for the explicit
checkpoint. The table uses SQLite commit plus checkpoint from the optimized
run because GlifiStore retires the WAL within commit. These measurements are
descriptive for the recorded device and dataset. The process RSS covers
both backends within each run, including database setup and all reopen checks.
At 50,000 rows it was 73.33 MiB with the baseline and 73.45 MiB with the
optimized engine. [Mixed-process RSS](https://github.com/gipidevdor/GlifiStore/blob/4b10974a105732bb0248c6c1b53dd476e1778107/engineering/evidence/fixed-width-point-local-2026-11-29/mixed-process-rss.csv)

The point path eliminated whole-payload encoding, comparison and checksum
work for the admitted commit. The measured implementation still copied the
catalog during staging and decoded the complete catalog on reopen. This workload contains a single table
with two fixed-width BIGINT columns. General page-backed row ownership, lazy
read and device power-loss qualification are separate obligations.

## Native verification

All 45 native Debug ASan/UBSan tests and six separate ThreadSanitizer tests
passed. The installed CMake consumer passed. The point recovery fixture
observed five logical sync requests and injected an I/O failure before the
first main apply. Replay matched the independent complete-encode snapshot
byte-for-byte and reopened with the expected SQL rows. The existing general
fault matrix passed 392 injected errors and 310 process cuts. Earlier
verification stopped at an ordering error in the final SQL oracle. The
oracle now projects its ordering key explicitly. [Initial oracle diagnosis](first-oracle-error.log)

- [ASan/UBSan](asan-tests.log)
- [Fault and recovery trace](fault-summary.log)
- [ThreadSanitizer](tsan-tests.log)
- [Installed consumer](install-consumer.log)
- [Pinned formatting](format.log)
