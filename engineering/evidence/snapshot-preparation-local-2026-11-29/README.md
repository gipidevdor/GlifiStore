# Native snapshot commit optimization

The baseline was `6231ccec40ad5c101801be58d8a55b8b0a5e93f2` and the
optimized source was `d78ca535989ed6da9076a8bddff47459ad1be810`. The optimized build combines
ownership transfer of the encoded SQL snapshot, comparison of logical page
spans, direct writes of full pages, native CRC32C selection, borrowed SQL
reopen and reuse of private mutation rows. Both builds use
the v2 layout and the same macOS `F_FULLFSYNC` policy.
[Optimized source hashes](SOURCE_SHA256SUMS)

## Native Release campaign

The matched C++23 builds ran on an Apple M4 with macOS 27.2.1 (26B131),
SDK 27.2 and APFS storage. Both used Apple Clang 21.0.0
(`clang-2100.4.1.1`), CMake 4.5.0, Ninja 1.13.2 and Release flags
`-O3 -DNDEBUG`. Neither benchmark executable included sanitizer
instrumentation. The binary hashes are recorded with the sample summaries.
[Archived machine-readable summary](https://github.com/gipidevdor/GlifiStore/blob/fefd7fd1ad67874c4bb2eb49b9d8ae3da8e4f9dc/engineering/evidence/snapshot-preparation-local-2026-11-29/performance-summary.json)

Build `glifistore_commit_benchmark` from both revisions with the same flags.
Run each executable in a fresh process with the same commit-cost options.

```sh
cmake -S "$source" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER=/usr/bin/clang++ -DBUILD_TESTING=OFF \
  -DGLIFISTORE_BENCHMARKS=ON
cmake --build "$build" --target glifistore_commit_benchmark
/usr/bin/time -l "$build/glifistore_commit_benchmark" \
  --directory "$scratch" --iterations 5 --max-bytes 4194304
```

The five process pairs alternated baseline-first and optimized-first.
Each process measured five iterations for each of the three API paths at
0, 64 KiB, 256 KiB, 1 MiB and 4 MiB, for 750 samples across ten processes.
The benchmark checked exact payload and generation on raw reopen and
validated the SQL row values, tick and catalog extent on SQL reopen. Across
both builds the 4 MiB input produced a 4,194,304-byte raw snapshot and a
4,197,343-byte SQL snapshot. Every timed sample observed zero main-file growth
and an empty WAL after commit.
[Archived latency samples](https://github.com/gipidevdor/GlifiStore/blob/fefd7fd1ad67874c4bb2eb49b9d8ae3da8e4f9dc/engineering/evidence/snapshot-preparation-local-2026-11-29/commit-latency-samples.csv)

The original report records per-path medians, paired latency differences and
whole-process peak RSS for the tested machine and payload bounds. Process RSS
includes setup, all workload sizes and modes, and verification.
[Archived report](https://github.com/gipidevdor/GlifiStore/blob/fefd7fd1ad67874c4bb2eb49b9d8ae3da8e4f9dc/engineering/evidence/snapshot-preparation-local-2026-11-29/README.md#native-release-campaign)
· [Archived RSS samples](https://github.com/gipidevdor/GlifiStore/blob/fefd7fd1ad67874c4bb2eb49b9d8ae3da8e4f9dc/engineering/evidence/snapshot-preparation-local-2026-11-29/commit-rss-samples.csv)

## Verification

All 37 native Debug ASan/UBSan tests, six separate ThreadSanitizer tests
and the installed CMake consumer passed. The snapshot fault suite included
392 returned I/O errors and 310 native process cuts, of which 328 exercised
a sampled transfer prefix. The owned commit regression checks retained input
at WAL retirement failure. The mutation regressions check public rollback and
duplicates across base and delta. The independent checksum fixture exercises
the native path and the portable selection with `-U__ARM_FEATURE_CRC32`.

- [Pinned clang-format write and check](format.log)
- [Native ASan/UBSan](asan-tests.log)
- [Fault and recovery campaign](fault-summary.log)
- [Installed CMake consumer](install-consumer.log)
- [Native ThreadSanitizer](tsan-tests.log)
- [Native and portable checksum equivalence](checksum-equivalence.log)

The first integration check rejected a direct storage include of a private
platform header. The final build resolves the checksum through a portable
internal declaration and a platform implementation compiled in both storage
variants. [Initial policy diagnosis](platform-boundary-first-rejected.log)
