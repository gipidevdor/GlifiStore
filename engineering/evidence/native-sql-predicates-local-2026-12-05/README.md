# Native SQL row, temporal and character predicates

Historical campaign. The final observations are available at the immutable Git
revision linked in this dossier. Reproduction sources and correctness records
are retained in the checkout.

GFS-EVID-NATIVE-SQL-PREDICATES-20261205 records native revision
`e01957ee387378040ed561adf8fd346290f8fde8` plus the measured
source patch. Tests and measurements ran on Apple M4 arm64, macOS 27.2.1,
SDK 27.2 and Apple Clang 21. [Host](environment.log) ·
[Runtime patch](source.patch) · [Source digests](SOURCE_SHA256SUMS)

## Exact predicate witnesses

The parser verifies row syntax, contextual words, parameter order,
comparison precedence and bounded node counts. Engine cases check row
equality, ordered comparisons, row NULL and DISTINCT tests, BETWEEN and IN.
An independent scalar oracle compares 49,152 results on delta and
consolidated layouts. [Oracle source](row-oracle/row-oracle.cpp) ·
[Method](row-oracle/row-oracle-method.md) · [Result](row-oracle/row-oracle-output.log)

The OVERLAPS witness compares all 256 configurations of two period pairs
over NULL and three dates against SQL scalar expressions. It covers
durations, negative offsets, zoned clocks and rollback after a later
overflow. The bounded SIMILAR TO witness covers Unicode, wildcards,
groups, alternatives, repetition, explicit bracket sets, escapes, NULL,
unsupported pattern operators, invalid encodings and rollback. The
parser and compiled executors retain their existing budgets.

## Root OVERLAPS scan

Both executables evaluate the same parameterized COUNT and agree with
the probe's independent fixture formula. The control builds the identical
source with root coordinate binding disabled. Seven AB/BA process pairs
per scenario warm and time seven queries in each process. The table shows
medians across process medians. When a predicate is admitted for direct
binding, column ordinals and constant coordinates are resolved once and
the usual seven expression visits are charged per input row.

| DATE input | Generic | Bound coordinates |
| --- | ---: | ---: |
| 1,000 nonnullable rows | 81.125 µs | 26.583 µs |
| 1,000 nullable rows | 80.542 µs | 28.542 µs |
| 100,000 nonnullable rows | 8.217 ms | 2.619 ms |
| 100,000 nullable rows | 8.737 ms | 2.850 ms |

The nonnullable 100,000-row process peak was 12,864 KiB generic and
12,816 KiB bound. The nullable control measured 12,864 and 12,784 KiB.
Peak includes database setup and repeated queries. These are native CPU
measurements. The bounded row operations preserve field visits and checked
diagnostics, and SIMILAR TO uses a word mask and the existing UTF-8 word
validator. These fixtures qualify the selected scalar coordinate binding.

[Raw observations](https://github.com/gipidevdor/GlifiStore/blob/09b8e42b56c5296956318efa4c43e5bc67171973/engineering/evidence/native-sql-predicates-local-2026-12-05/overlaps/raw.jsonl) · [Medians by scenario](https://github.com/gipidevdor/GlifiStore/blob/09b8e42b56c5296956318efa4c43e5bc67171973/engineering/evidence/native-sql-predicates-local-2026-12-05/overlaps/summary.csv)

To reproduce, apply the [runtime patch](source.patch) to the recorded
revision and build the native Release engine. Compile a second copy of the
executor with the [control patch](overlaps/overlap-control.patch) using
the same executor flags. Link [the probe](overlaps/overlaps-probe.cpp) with
`xcrun clang++ -O3 -DNDEBUG -std=c++23`, the project include directory,
the native engine, grammar, storage and foundation archives, and
`-framework CoreFoundation`. For the control, pass the alternate executor
object before the engine archive. Run
`python3 overlaps/run-overlaps.py CONTROL CANDIDATE NEW_OUTPUT_DIRECTORY`.
[Executable identities](overlaps/binaries.sha256)

## Native verification

Release and ASan/UBSan each passed 80 tests. The TSan concurrency
profile passed 12 tests. The separate concurrent writer fault check passed
with its format prerequisite. The measured source reconstructed byte for
byte from the published baseline and the runtime patch.
[Release](release-tests.log) · [ASan/UBSan](sanitizer-tests.log) ·
[TSan](tsan-tests.log) · [Writer fault](tsan-writer-tests.log) ·
[Artifact checksums](SHA256SUMS)

## Prepared predicate refinements

The final matched comparison extends this campaign with paired results
for the refined tuple, pattern and period predicates. It retains this
chapter's isolated control and source identity for reproducing the
original coordinate binding. [Refined native and reference comparison](refinements/README.md)
