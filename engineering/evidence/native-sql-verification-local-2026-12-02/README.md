# Native SQL verification and bounded LIKE preparation

The control is commit `7d8ee188f3c2c7e837c3e19bc9bf42fb43cc3649`. The candidate
uses the same source with the parser and matcher changes and the explicit
defaults in [runtime.patch](runtime.patch). [Control digests](BASELINE_SHA256SUMS)
and [candidate digests](SOURCE_SHA256SUMS) identify the changed source files. Measurements ran on an Apple M4
(`Mac16,3`), macOS 27.2.1 (26B131), SDK 27.2, arm64, Apple Clang 21.0.0, C++23
and native Release `-O3 -DNDEBUG`.

## Checked SQL outcomes

The prior executable rejects `CASE at WHEN 1 THEN 2 END` with `expected 'time'`
at byte 15 and accepts the unparenthesized forms `1=1=TRUE` and
`TRUE = NOT FALSE`. Frontend assertions now cover the first rejected byte,
the legal parenthesized forms, truth tests and logical composition. The shared
SQL logic fixture checks contextual CASE and parenthesized comparisons against
independent values on both engines. The new native fixture and C++ engine
cases check exact DECIMAL scales, temporal normalization, typed argument
admission, mixed layouts, rollback, pinned reads and reopen.

The LIKE property checks compare 180 ASCII inputs with an independent
row-by-row dynamic-programming oracle. Multibyte, NULL and competing malformed
inputs exercise both sides of the inline boundary and the established diagnostic
order. The [coverage matrix](../../../docs/development/sql-logic-testing.md#implemented-sql-verification-matrix)
records other admitted SQL families and their witnesses.

## Paired Release measurements

The [probe](like-scan.cpp) runs the public in-memory query `SELECT COUNT(*) FROM
fixture WHERE v LIKE ?` on a one-worker database. Each query verifies a count
computed independently from four known subject classes. The corpus includes an
empty pattern, anchored prefix, literal middle island, mixed middle island, and
a 33-atom literal island that uses heap storage. Setup and the first checked query
of each class are outside the timed interval. Each pair alternates process order.
There are nine fresh process pairs at each input size, with 16,384 timed queries
per case for one row and 16 per case for 8,192 rows. The timed interval includes
checking the returned scalar.

| Pattern, 8,192 rows | Control median | Candidate median | Median paired change |
| --- | ---: | ---: | ---: |
| Empty | 1.089 ms | 1.106 ms | +1.4% |
| Anchored | 2.696 ms | 1.486 ms | −45.1% |
| Literal island | 3.779 ms | 2.307 ms | −38.7% |
| Mixed island | 4.550 ms | 3.336 ms | −27.0% |
| Long literal island | 5.203 ms | 5.194 ms | −0.7% |

At one row the paired median changes were −23.5% for the anchored pattern,
−23.8% for the literal island, and −17.6% for the mixed island. Empty and long
controls varied by +2.2% and +2.0% respectively in paired medians.
[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/3ea263cd5a270a99961fd9dcd631a6d7fd4c44fd/engineering/evidence/native-sql-verification-local-2026-12-02/paired.csv) and [per-shape ranges](https://github.com/gipidevdor/GlifiStore/blob/3ea263cd5a270a99961fd9dcd631a6d7fd4c44fd/engineering/evidence/native-sql-verification-local-2026-12-02/summary.csv) preserve
run order and variability. [Process peaks](https://github.com/gipidevdor/GlifiStore/blob/3ea263cd5a270a99961fd9dcd631a6d7fd4c44fd/engineering/evidence/native-sql-verification-local-2026-12-02/peak.csv) include table creation and
all five query cases. The median for 8,192 rows was 6,717,440 bytes in the
control and 6,897,664 bytes in the candidate (+176 KiB).
At one row the medians were 5,816,320 and 5,832,704 bytes respectively
(+16 KiB).
These are end-to-end in-memory observations and describe the measured fixtures.

## Reproduction

Use clean native worktrees at the control revision. Apply `runtime.patch` with
`git apply --unidiff-zero` to the candidate worktree and verify each changed
source file against its manifest. In each worktree build and link with the
pinned formatter and native toolchain. `EVIDENCE` names this evidence directory.

```sh
cmake --preset release -G Ninja
cmake --build --preset release --target glifistore
/usr/bin/clang++ -std=c++23 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -Werror \
  -I include "$EVIDENCE/like-scan.cpp" build/libglifistore_engine.a \
  build/libglifistore_storage.a build/libglifistore_grammar.a \
  build/libglifistore_foundation.a -framework CoreFoundation -o like-scan
```

Run the matched binaries serially for each of the nine pairs, first with
one row and then with 8,192 rows. Odd pairs run control then candidate and
even pairs reverse that order. Each process emits the per-case rows, repetition
count, oracle value, elapsed nanoseconds per query and peak resident bytes.
The paired change is the median of `100 * (candidate / control - 1)` across
matching pairs. Read and write scope, admitted parser differences and verification
limits remain those of the [prototype SQL contract](../../../docs/spec/client-semantics-v1.md).

[Native Release](release-tests.log) passed 76 tests with the test-only reference
profile enabled.

## Native analysis and exercised branches

The default aggregate values in `MemoryPointCell` and `RootSet` are explicit.
They preserve SQL NULL and null page references and satisfy the stricter
Clang 23 designated-field diagnostic. The standard bounded fuzz profile then
passed with all configured warnings active. It ran 10,000
[SQL frontend](quality/fuzz-sql_frontend.log) executions, 10,000
[catalog decoder](quality/fuzz-catalog_decoder.log) executions and 3,824
[snapshot](quality/fuzz-snapshot_file.log) executions before the time cap.
Select the installed Clang 23 with `GLIFISTORE_FUZZ_CXX` for `scripts/dev.sh fuzz`.

[Scoped clang-tidy](quality/sql-clang-tidy-final.log) 23.1.6 used the repository
configuration and `--warnings-as-errors=*` on the parser and executor's regular
and fault compilation entries. The run completed with zero diagnostics.

[Focused native coverage](quality/coverage-sql-tests.log) ran 24 tests including
all eight reference fixtures. The per-binary AppleClang/Xcode reports are kept
for [frontend](quality/coverage-glifistore_sql_tests.txt),
[engine](quality/coverage-glifistore_engine_tests.txt),
[property](quality/coverage-glifistore_property_tests.txt) and
[SQL logic](quality/coverage-glifistore_sqllogictest.txt) tests.
[Edited conditions](quality/coverage-diff-branches.txt) each reached both outcomes
in the selected test set. [Function-level observations](quality/coverage-relevant-functions.txt)
show which unchanged parser branches remained unobserved by the selected tests.
Coverage counts observed execution under the selected instrumentation.

Configure the `coverage` preset using Apple Clang and the test reference package.
Build `glifistore_sql_tests`, `glifistore_engine_tests`, `glifistore_property_tests`
and `glifistore_sqllogictest`. Run CTest with `-R '^(sql|engine|property|sql_logic_.*)$'`,
merge each executable's raw profiles with matching `xcrun llvm-profdata merge -sparse`,
and report its own `src/parser/parser.cpp` and `src/execution/executor.cpp` with
`xcrun llvm-cov report`. Keep the reports per executable when comparing coverage.

The full `scripts/dev.sh verify` profile passed 76 tests with ASan and UBSan
and the test reference enabled. The [sanitizer log](quality/asan-ubsan.log)
and [installed consumer](quality/install-consumer.log) record their outcomes.
The separate `scripts/dev.sh races` profile passed all [11 checks](quality/tsan.log).
The project `scripts/dev.sh analyze` profile passed across the production and
fault-instrumented targets with [clang-tidy 23.1.6](quality/static-analysis-tool.log).
See the [profile build log](quality/static-analysis.log).
