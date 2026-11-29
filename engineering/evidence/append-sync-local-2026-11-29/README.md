# Validated append and main synchronization coalescing

Baseline `4b10974a105732bb0248c6c1b53dd476e1778107`. Optimized source
`3e53d45320e32839f27509df48c1b9f1b4a729cc`. The changes extend a validated private transaction
candidate with detached INSERT rows and combine main data with first-root
synchronization under the existing v2 WAL. [Source hashes](SOURCE_SHA256SUMS)

## Historical paired native measurements

The benchmark results are preserved at their publication revision. [Archived files](https://github.com/gipidevdor/GlifiStore/tree/fc6fe3610fe4b1248f47fc7506186d3fe24a884e/engineering/evidence/append-sync-local-2026-11-29)

Apple M4, macOS 27.2.1 (26B131), APFS, Apple Clang 21.0.0, C++23, CMake 4.5.0,
Ninja and SQLite 3.54.1. Both native builds used Release `-O3 -DNDEBUG`.
The same optional comparator ran on both versions. Rebuild each revision
with the following options. Use five samples for each file or memory
population. Add `--workload point-update` for the point fixture.

```sh
cmake -S "$source" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER=/usr/bin/clang++ -DBUILD_TESTING=OFF \
  -DGLIFISTORE_SQLITE_COMPARISON=ON -DSQLite3_ROOT=/opt/homebrew/opt/sqlite
cmake --build "$build" --parallel 5 --target glifistore_sqlite_comparison
/usr/bin/time -l "$build/glifistore_sqlite_comparison" \
  --rows "$rows" --samples 5 --mode file --directory "$scratch"
```

Twelve fresh processes contributed five engine pairs each, for 120 verified
engine samples. The order of the two versions alternated by fixture, and the
comparator alternated backend order between samples. Bulk timing includes
all 128-row INSERT batches in the transaction, commit and explicit SQLite
TRUNCATE checkpoint in file mode. The staged point workload reports execution,
commit and SQLite checkpoint separately. Effective SQLite settings include WAL,
`synchronous=FULL`, `fullfsync=ON`, `checkpoint_fullfsync=ON` and disabled automatic
checkpointing. Every file sample verified its reopened data.
[Summary](https://github.com/gipidevdor/GlifiStore/blob/fc6fe3610fe4b1248f47fc7506186d3fe24a884e/engineering/evidence/append-sync-local-2026-11-29/performance-summary.json) · [50,000-row baseline](https://github.com/gipidevdor/GlifiStore/blob/fc6fe3610fe4b1248f47fc7506186d3fe24a884e/engineering/evidence/append-sync-local-2026-11-29/baseline-bulk-file-50000.jsonl) · [50,000-row optimized](https://github.com/gipidevdor/GlifiStore/blob/fc6fe3610fe4b1248f47fc7506186d3fe24a884e/engineering/evidence/append-sync-local-2026-11-29/optimized-bulk-file-50000.jsonl)

| Workload | GlifiStore baseline (ms) | GlifiStore optimized (ms) | SQLite paired (ms) |
| --- | ---: | ---: | ---: |
| Bulk insert, memory, 1,000 rows | 0.885 | 0.658 | 0.286 |
| Bulk insert, memory, 10,000 rows | 29.148 | 6.484 | 2.619 |
| Bulk insert, file, 1,000 rows | 19.964 | 15.908 | 11.980 |
| Bulk insert, file, 10,000 rows | 47.961 | 22.943 | 14.880 |
| Bulk insert, file, 50,000 rows | 615.573 | 49.942 | 29.013 |
| Point commit with checkpoint, file, 50,000 rows | 19.708 | 15.750 | 11.020 |

The matched point-commit fixture still copies the catalog during statement
staging. Its commit phase reflects the reduced synchronization sequence.
Sync counts describe logical requests, and the campaign does not qualify
device behavior under power loss. At 50,000 bulk-insert rows the mixed
process peak RSS was 65.56 MiB before and 17.84 MiB after. Each process
ran both engines, including setup and verification. [Mixed-process RSS](https://github.com/gipidevdor/GlifiStore/blob/fc6fe3610fe4b1248f47fc7506186d3fe24a884e/engineering/evidence/append-sync-local-2026-11-29/mixed-process-rss.csv)

## Native verification

All 45 native Debug ASan/UBSan tests, six separate ThreadSanitizer tests
and the installed CMake consumer passed. The general storage fault matrix
recorded 380 injected errors and 304 process cuts, including 328 sampled
transfer prefixes. The point trace confirmed four logical sync requests.
Additional fixtures verified a valid target root with partial main data,
interruption with a sole matching root during both commit and recovery,
and failure synchronizing the complete WAL before recovery writes. The
append regressions exercised SQL error parity, candidate preservation,
mixed base and delta, stale merge and exact reopen.

- [ASan/UBSan](asan-tests.log)
- [Fault and recovery trace](fault-summary.log)
- [ThreadSanitizer](tsan-tests.log)
- [Installed CMake consumer](install-consumer.log)
- [Pinned formatting](format.log)
