# Native catalog and filtered SQL refinements on Apple M4

**GFS-EVID-NATIVE-PAGED-SQL-20261204** compares baseline
`beed6ee730a037fc8d8737b1ffe2bd7bc9e2c2a4` with the integrated patch.
The native Release builds used Apple M4 arm64, macOS 27.2.1 (26B131),
SDK 27.2, Apple Clang 21.0.0, CMake 4.5.1 and Ninja 1.13.2.
Timed workloads ran serially. The file fixtures used internal
solid-state APFS on AC power. Other host activity was uncontrolled.
[Host and library](environment.log) · [Integrated timing intervals](measurement.log) ·
[Runtime patch](runtime.patch) · [Baseline source](BASE_SOURCE_SHA256SUMS) ·
[Candidate source](SOURCE_SHA256SUMS) · [Baseline compiler commands](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-paged-sql-local-2026-12-04/base-compile-commands.json) ·
[Candidate compiler commands](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-paged-sql-local-2026-12-04/candidate-compile-commands.json)

The original timed results and compiler command records are available in the
[immutable benchmark archive](https://github.com/gipidevdor/GlifiStore/tree/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-paged-sql-local-2026-12-04). The method and native
correctness logs remain in the current checkout.

## Exact matched performance observations

| Measurement | Baseline median | Candidate median | Paired speedup |
| --- | ---: | ---: | ---: |
| Isolated keyed TEXT catalog encoding, 100,000 rows | 4.725 ms | 2.385 ms | 1.99× |
| Expanding TEXT UPDATE COMMIT, 100,000 rows | 22.515 ms | 20.538 ms | 1.10× |
| Top 16 with WHERE TRUE, 100,000 rows | 28.185 ms | 7.191 ms | 3.93× |
| Top 16 with a direct BIGINT filter matching half the rows, 100,000 rows | 13.769 ms | 3.677 ms | 3.76× |
| Top 16 with 32 BIGINT matches, 100,000 rows | 519.823 µs | 99.013 µs | 5.26× |
| Unicode-prefix LIKE, 32,768 rows | 5.080 ms | 1.103 ms | 4.62× |
| Unicode-scalar LIKE, 32,768 rows | 5.208 ms | 1.214 ms | 4.29× |

The encoding control isolates the indexed codec translation unit. Every
run checks canonical byte equality. The 1,000-row keyed control measured
47.916 and 47.875 µs. At 100,000 native BIGINT rows the medians were
0.492 and 0.482 ms. The peak for the keyed TEXT probe rose by 32 KiB.
The exact-extent path still checks the entire catalog and discards private
output on mismatch before restarting the growing encoder.
[Encoding method](encode/method.md) · [Encoding raw](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-paged-sql-local-2026-12-04/encode/paired-encode.jsonl) ·
[Encoding summary](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-paged-sql-local-2026-12-04/encode/encode-summary.csv)

The integrated UPDATE control changes one bound value from 4 to 43 bytes and
checks every key and value after reopen. At 100,000 rows preparation was
25.500 and 24.584 µs. The total including preparation, commit and WAL
retirement fell from 22.543 to 20.563 ms. The independent reference at version
3.54.1 completed that total in 11.000 ms with WAL, synchronous FULL, fullfsync,
checkpoint_fullfsync and explicit TRUNCATE. Its COMMIT with live WAL took
7.129 ms. The 1,000-row GlifiStore totals were 14.971 and 14.953 ms.
Their preparation medians were 18.666 and 30.375 µs. The ordinary file
path still encodes the complete catalog and discovers changed logical pages.
[Transaction raw](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-paged-sql-local-2026-12-04/transaction/variable-width.jsonl) ·
[Transactions by phase](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-paged-sql-local-2026-12-04/transaction/variable-width-summary.csv)

The filtered ordering probe checks exact values, order and digests for every
pair. At 100,000 rows with WHERE TRUE, whole-process peak RSS fell from
25.98 to 16.81 MiB. The existing unfiltered route measured 7.174 and 7.132 ms
with identical 16.80 MiB median RSS. The compound-predicate fallback measured
31.568 and 31.997 ms with overlapping observed ranges. The 32-row control
measured 3.069 and 3.056 µs. The admitted implementation retains the full
comparison sort on compact candidates.
[Ordering method](order/reproduction.md) ·
[Ordering raw](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-paged-sql-local-2026-12-04/order/raw.jsonl) · [Ordering summary](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-paged-sql-local-2026-12-04/order/summary.json)

The character probe verifies every scalar result in sixteen workloads and
two sizes. The wider-input cases scan a shared mixed-text fixture. At 32,768
rows the direct TEXT equality COUNT controls moved from 0.381 to 0.407 ms
for COUNT(*) and from 0.379 to 0.405 ms for COUNT(column). At one row the
long-pattern case measured 0.878 and 0.897 µs. Whole-process peak at 32,768
rows increased by 16 KiB. These controls are separate from the qualified
Unicode LIKE speedups.
[TEXT predicate method](text/README.md) ·
[TEXT raw](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-paged-sql-local-2026-12-04/text/paired.jsonl) · [TEXT summary](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-paged-sql-local-2026-12-04/text/summary.csv) · [TEXT peaks](https://github.com/gipidevdor/GlifiStore/blob/55972c3dba4aef83706eb39298d5efa12f84f714/engineering/evidence/native-paged-sql-local-2026-12-04/text/peak.csv)

## Paged row revision

The existing row replacement planner composes its new row-directory root
with the new descriptor and catalog-path planner. A test publishes the
combined images with a new root set through the file owner and compares
the original and reopened typed rows. A separate witness checks a height-two
name path against independently encoded images, including an untouched
sibling within the leaf and the unselected branches. It rejects stale
descriptor references, malformed fences, out-of-bounds destination counts,
aliasing and checked read failures. The schema-backed test publishes and
reopens a revised table under an exact 1 MiB binary name and confirms
that the earlier descriptor is still readable. This is an internal paged
milestone. Live SQL cutover and retirement retain independent gates.
[Planner model](../../../docs/spec/models/paged-catalog-row-revision.md)

## Integrated verification

The final candidate passed all 79 native Release tests, all 76 ASan/UBSan
tests and all 11 ThreadSanitizer profile tests. Both paged composition
tests also passed in the dedicated ThreadSanitizer run. Release and
ASan/UBSan include differential SQL tests. Only uninstrumented Release
programs produced the performance observations.
[Release](release-final-tests.log) · [ASan and UBSan](sanitizers-final-tests.log) ·
[ThreadSanitizer](tsan-tests.log) · [Paged ThreadSanitizer](tsan-paged-tests.log) ·
[Artifact manifest](SHA256SUMS)

## Reproduction

Use clean native Release builds from the declared baseline and the baseline
plus the retained runtime patch. Enable the optional reference comparison
with exported compiler commands as in the
[stock comparison guide](../../../docs/development/reference-comparison.md).
Use the same native reference package, pinned formatter and host settings
for both. Each linked probe method identifies its repeat count, exact
oracles and the timed interval.

For the durable control, build the existing
[variable-width probe](../native-reference-comparison-local-2026-12-02/extended/variable-width.cpp)
in both worktrees using the
[build adapter](../native-reference-complete-local-2026-12-01/build-adapter.py).
Use a scratch copy of the probe source because the adapter writes the
compiler invocation next to that source. Set `PRIOR_OBSERVER` to the
prior campaign's variable-width runner and supply an empty database scratch
parent and a new results directory.

```sh
python3 transaction/run-transaction.py "$PRIOR_OBSERVER" "$PRIOR_BINARY" \
    "$CANDIDATE_BINARY" "$DATABASE_SCRATCH" "$RESULTS" "$BASE_REVISION"
```

The measured file intervals describe software protocol boundaries. The
encoding and read controls have separate process high-water marks. Run
populations serially and keep instrumented correctness suites separate.
