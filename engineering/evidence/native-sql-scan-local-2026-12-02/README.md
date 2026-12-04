# Native LIKE validation and filtered COUNT

The control is commit `7d8ee188f3c2c7e837c3e19bc9bf42fb43cc3649` with the
[previous SQL iteration](../native-sql-verification-local-2026-12-02/runtime.patch)
applied. This is the runtime present before this review. The candidate adds
[the current changes](iteration.patch). Check the affected runtime files against
[the control manifest](BASELINE_SHA256SUMS) and [the candidate manifest](SOURCE_SHA256SUMS).

The matched Release probes ran on an arm64 Apple M4 with macOS 27.2.1 (26B131),
SDK 27.2, Apple Clang 21.0.0, C++23, and `-O3 -DNDEBUG`. They use the public
one-worker in-memory API and a four-column row table. Four independently
classified input rows repeat through the fixture. The timed interval includes
checking the exact returned count. Catalog creation, inserts and the first
query of each case run outside that interval.

## Changes and witnesses

- The quantifier guard recognizes contextual `at` as a column in
  `SELECT DISTINCT at` and `SELECT ALL at + 1`. An `AT TIME ZONE` suffix on a
  column named `distinct` or `all` continues through the ordinary expression.
  The prior runtime returned `expected 'time'` for the column forms. Native
  AST witnesses check qualified expansion, valid suffixes, and syntax offsets.
- LIKE charges an admitted ASCII prefix in bulk, then uses the existing UTF-8
  decoder for the remaining subject. Added property witnesses check 192
  code-point, malformed-byte and tail cases, plus seven exact work and
  diagnostic boundary cases. Pattern and subject validation order is unchanged.
- Single ungrouped `COUNT(*)` and direct non-nullable `COUNT(column)` can use
  cardinality for any bound WHERE expression. The scalar evaluator still visits
  predicates in encounter order and uses the existing work charges. Native
  witnesses compare exact results and first failures with the ordinary group
  path for row, mixed, materialized and pinned inputs. Separate witnesses cover
  NULL predicates, empty input, windows and the 10-million-unit work edge.

## Paired observations

The [probe source](sql-scan.cpp) checks eight workloads at one row and 32,768
rows. A second 32,768-row experiment runs only `COUNT(id)` with the matching
TEXT predicate to isolate process peak RSS from the other queries. The LIKE
workloads use `COUNT(*) + 0` to keep the ordinary aggregation path on both
sources. The generic count control uses `COUNT(id) + 0`. The direct COUNT
workloads use TEXT equality to exclude the BIGINT and LIKE fast paths.

| Workload, 32,768 rows | Control median | Candidate median | Paired median change |
| --- | ---: | ---: | ---: |
| LIKE empty pattern, ASCII input | 5.481 ms | 1.776 ms | −67.4% |
| LIKE ASCII prefix | 7.098 ms | 3.241 ms | −54.1% |
| LIKE ASCII literal island | 12.584 ms | 7.668 ms | −36.9% |
| LIKE Unicode prefix | 6.794 ms | 6.659 ms | −1.8% |
| COUNT(*) with matching TEXT filter | 4.037 ms | 3.593 ms | −10.1% |
| COUNT(non-nullable column) with matching TEXT filter | 4.521 ms | 3.591 ms | −20.6% |
| COUNT(*) with no matches | 3.777 ms | 3.465 ms | −5.1% |
| Generic computed COUNT control | 4.445 ms | 4.322 ms | −2.1% |

For one row the paired median moved by −6.5% for the ASCII prefix and +1.2%
for the Unicode prefix. [Matched observations](https://github.com/gipidevdor/GlifiStore/blob/6a864164088a649081a316f6b6d54b14a7b21f28/engineering/evidence/native-sql-scan-local-2026-12-02/paired.csv) and [full ranges](https://github.com/gipidevdor/GlifiStore/blob/6a864164088a649081a316f6b6d54b14a7b21f28/engineering/evidence/native-sql-scan-local-2026-12-02/summary.csv)
record the variability of all cases. Nine alternating process pairs were run in
each of three modes, producing 153 paired timing observations and 54 process peaks.

The [isolated count process](https://github.com/gipidevdor/GlifiStore/blob/6a864164088a649081a316f6b6d54b14a7b21f28/engineering/evidence/native-sql-scan-local-2026-12-02/peak.csv) measured a median of 13,533,184 bytes
before and 13,172,736 bytes after, a reduction of 352 KiB. That process includes
fixture setup and repeated checks of the same count. The 32,768-row process with
all cases moved from 13,615,104 to 13,598,720 bytes. The one-row process moved
from 5,783,552 to 5,816,320 bytes. These figures describe the measured fixtures.

## Reproduction

Use two clean native worktrees from the stated revision. Apply the previous
runtime patch with `git apply --unidiff-zero` to both trees. Apply
`iteration.patch` only to the candidate and verify each source manifest before
building. Set `EVIDENCE` to this directory and select the project's pinned
formatter.

```sh
cmake --preset release -G Ninja
cmake --build --preset release --target glifistore
/usr/bin/clang++ -std=c++23 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -Werror \
  -I include "$EVIDENCE/sql-scan.cpp" build/libglifistore_engine.a \
  build/libglifistore_storage.a build/libglifistore_grammar.a \
  build/libglifistore_foundation.a -framework CoreFoundation -o sql-scan
```

Run the matched binaries serially for each of the nine pairs, first with
`1`, then `32768`, and then `32768 count-column`. Odd pairs run control then
candidate. Even pairs reverse the order. The probe performs 16,384 timed queries
per case at one row and eight per case at 32,768 rows. Each measurement records
repetitions, expected count and average nanoseconds per query. The paired change
is the median of `100 * (candidate / control - 1)` across matching pairs.

## Native verification

[Release](release-tests.log) passed 76 tests with the independent reference
fixtures enabled. [Focused coverage](quality/coverage-sql-tests.log) ran 24 SQL,
engine, property and logic tests including eight differential cases. The
[edited-line branch report](quality/coverage-changed-branches.txt) records both
outcomes for nine of ten executor conditions and four of six parser conditions.
Both AT/TIME outcomes were exercised. The unobserved directions include the
null work counter route and existing alternate quantifier lookahead conditions.
The per-executable reports for [engine](quality/coverage-glifistore_engine_tests.txt),
[property](quality/coverage-glifistore_property_tests.txt),
[frontend](quality/coverage-glifistore_sql_tests.txt) and
[SQL logic](quality/coverage-glifistore_sqllogictest.txt) use matching AppleClang
and Xcode profile tools. These counts describe the selected executable profiles.

The strict `scripts/dev.sh fuzz` profile used Homebrew LLVM 23.1.6 with
`GLIFISTORE_FUZZ_CXX` selecting that compiler. It passed 10,000
[frontend](quality/fuzz-sql_frontend.log) executions, 10,000
[catalog](quality/fuzz-catalog_decoder.log) executions and 3,779
[snapshot](quality/fuzz-snapshot_file.log) executions at the time cap.
[Scoped clang-tidy](quality/clang-tidy.log) 23.1.6 reported zero diagnostics in
the parser and executor under the repository checks and fatal-warning policy.

For coverage, configure the `coverage` preset using Apple Clang and the
test-reference development package. Build `glifistore_sql_tests`,
`glifistore_engine_tests`, `glifistore_property_tests` and `glifistore_sqllogictest`.
Run `ctest --test-dir build -R '^(sql|engine|property|sql_logic_.*)$'`, merge each
executable's profiles with matching `xcrun llvm-profdata merge -sparse`, and
report its parser and executor sources separately with `xcrun llvm-cov report`.

The full `scripts/dev.sh verify` profile passed 76 tests with ASan and UBSan
and the independent reference enabled. See the [sanitizer log](quality/asan-ubsan.log)
and [installed consumer](quality/install-consumer.log). The separate
`scripts/dev.sh races` profile passed all [11 checks](quality/tsan.log).
