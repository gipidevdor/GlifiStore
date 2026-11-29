# SQLite baseline and wide-column campaign — 2026-11-29

Scope: `GFS-SQLITE-WIDE-001` and `GFS-SQLITE-BENCH-001`. The overarching capacity
and performance requirement `GFS-SQLITE-001` remains planned. This campaign does
not establish general SQLite parity or fivefold performance.

## Immutable inputs

Accepted source commit: `5b042d93d04ccc730291cf1c09d62927f155af32`, tree
`4659b69761549dc5bd402a11ea12ae246cfb6ab1`, based on parent
`d582347694c4eebbef2f511659e9620b7fcc117e`.
The source commit contains only the reviewed SQLite/capacity changes on that
parent. Builds and tests ran in an owned detached worktree; its source status
was clean before and after accepted verification. Other unfinished work and
evidence were not adopted.

`tested-source.patch` reconstructs the accepted tree from the named parent using
an isolated index. `final-source-check.json` records that reconstruction and clean
source check. `SOURCE_SHA256SUMS` identifies the frozen repository inputs excluding
historical evidence; `compile-commands-release.json` records the measured build.
Later evidence/status annotations are reporting changes, not earlier tested bytes.
The local `.gitattributes` preserves patch bytes as opaque evidence: diff context
markers must not be normalized or mistaken for source trailing whitespace.

## Platform and configuration

- macOS 27.2.1 (26B131), arm64, Apple M4, 16 GiB RAM, internal APFS SSD.
- Apple Clang 21.0.0, SDK 27.2, C++23, CMake 4.5.0, Ninja.
- One reusable build tree: first Debug ASan/UBSan, then uninstrumented Release.
- SQLite headers/runtime 3.54.0, linked from the installed Apple SDK/system library.
  Exact source ID, compile options and effective limits are in each JSONL header.
- clang-format 21.1.8; 62 native sources in the delivered worktree were checked.
- Background activity, CPU frequency and device caches were not controlled. These
  are descriptive local observations with five samples, not confidence intervals.

`environment.json` retains the platform queries and filesystem identification.
SQLite is an optional comparison dependency; it is not linked into the engine.

## Verification

The prior models and ADRs were reviewed before implementation. Exact commands,
with paths relative to the owned cache directory, were:

```sh
cmake -S source -B source/build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTING=ON -DGLIFISTORE_SANITIZERS=ON -DGLIFISTORE_SQLITE_COMPARISON=ON
cmake --build source/build --parallel 3
GLIFISTORE_TEST_DIRECTORY="$PWD/source/build/test-databases" \
  ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir source/build --output-on-failure --parallel 2 --no-tests=error
```

Result: **28/28 tests passed** in 36.06 seconds without sanitizer diagnostics.
The capacity suite exercised 10,000-column CREATE in memory/file modes; atomic
rejection at 10,001; sparse mixed base/delta rows; distinct endpoint values;
star/individual projection, WHERE, aggregate/grouping and name errors; ORDER BY
key boundaries; canonical codec roundtrip; malformed stored width and reopen.
Fixtures remain below 3 MiB. The full runtime/fault suites also passed.

The first source attempt, `6236ece7ddef17d2cbd7089a549e75b1362d357a`, passed 27/28
tests: `assurance_metadata` found a missing generated evidence row after concurrent
metadata reporting. The row was regenerated and committed in the detached source,
then the full 28-test campaign passed on `efff76f72e873c3bd52b6ede41f557aa4faedb1a`.
No runtime code changed for that correction. After integrating the separately
committed current-format admission change, verification and measurements were
repeated on the accepted source named above. Superseded observations and provenance
were pruned under the two-campaign retention policy; their
[historical revision](https://github.com/gipidevdor/GlifiStore/tree/9398a282e4c37540ce4b1d174f2e63a57eba1fea/engineering/evidence/sqlite-baseline-local-2026-11-29/preintegration)
remains inspectable in Git. The failed correctness output is retained as
`tests-asan-first.log`.

Release verification used the same source and build tree:

```sh
cmake -S source -B source/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTING=ON -DGLIFISTORE_SANITIZERS=OFF \
  -DGLIFISTORE_THREAD_SANITIZER=OFF -DGLIFISTORE_SQLITE_COMPARISON=ON
cmake --build source/build --parallel 3
GLIFISTORE_TEST_DIRECTORY="$PWD/source/build/test-databases" \
  ctest --test-dir source/build --output-on-failure --parallel 2 --no-tests=error
```

Result: **28/28 tests passed** in 18.56 seconds. The installed standalone consumer
passed in both configurations using `cmake -DBUILD_DIR=build -P
scripts/verify-install.cmake` from the detached source root. Thirteen invalid CLI
cases returned usage failure before creating paths. Oracle boundaries at 1, 997
and 998 rows passed. File mode passed reopen and existing-parent sentinel/cleanup
checks. A missing scratch parent returned failure without samples or a ratio.

Finally, configuration with `GLIFISTORE_SQLITE_COMPARISON=OFF` and
`CMAKE_DISABLE_FIND_PACKAGE_SQLite3=TRUE`, followed by building `glifistore` and
`glifistore_quality_checks`, passed. This checks optional dependency isolation.
The delivered native workflow enables the optional correctness comparison in its
sanitizer job; actionlint passed. Workflow and documentation/report annotations
are identified separately in `REPORT_SHA256SUMS`; hosted execution is separate.

## Initial paired observations

Commands used `--rows 1000` and `--rows 10000`, each with `--samples 5`, separately
for `--mode memory` and `--mode file --directory <owned-scratch-parent>`.
Inputs were identical 128-row batches in one transaction. Both backends parsed
each batch anew. Aggregates were checked against exact independent integer
oracles; file runs were also reopened and checked. No indexes were declared.

The file-mode SQLite configuration was WAL, synchronous FULL, fullfsync ON,
checkpoint_fullfsync ON and automatic checkpoints disabled, with a checked
TRUNCATE checkpoint inside insertion timing. GlifiStore used its normal macOS
commit and full-sync protocol. This records policies, not proven physical
durability equivalence. Aggregate queries used recently populated databases,
so these are warm, bounded scans rather than cold-storage measurements.

| Mode | Rows | Operation | GlifiStore median ms | SQLite median ms | SQLite / GlifiStore |
| --- | ---: | --- | ---: | ---: | ---: |
| Memory | 1000 | Bulk insert | 1.115917 | 0.278292 | 0.249384 |
| Memory | 1000 | Aggregate | 0.037625 | 0.056333 | 1.497223 |
| Memory | 10000 | Bulk insert | 44.577917 | 2.633875 | 0.059085 |
| Memory | 10000 | Aggregate | 0.308959 | 0.469416 | 1.519347 |
| File | 1000 | Bulk insert | 19.963084 | 1.580334 | 0.079163 |
| File | 1000 | Aggregate | 0.050125 | 0.091333 | 1.822105 |
| File | 10000 | Bulk insert | 67.055875 | 5.066667 | 0.075559 |
| File | 10000 | Aggregate | 0.316416 | 0.490458 | 1.550042 |

A ratio above one means GlifiStore was faster in that population. Insert parity
is not reached; none of these observations reaches the fivefold target. The
remaining full-catalog candidate copy/validation path is a source-identified
scaling concern, not a profiler-derived attribution of all measured insertion time.
Do not combine the eight populations into a general speedup claim.

## Remaining limits

The delivered increment establishes schema/sparse-row capacity at 10,000 columns,
five times SQLite's default 2000. SQLite's configurable 32767-column ceiling is
still higher. The 8192-expression-node bound prevents a fully specified 10,000-value
INSERT; all-NOT-NULL wide-row insertion is not established by this milestone.
The global million-cell and 64 MiB serialized catalog limits remain unchanged.

Wide SELECT column lookup is prepared privately once; narrow queries retain their
earlier path. ORDER BY alias resolution can still be quadratic, and mutation
lookup, materialization, full-catalog copying and serialization need further work.
Indexes, external-memory catalogs/operators, streamed values, full SQL semantics,
larger datasets, concurrency acceptance and complete capacity/performance matrices
remain open. No product/release gate, durability qualification, DAL or certification
is closed by this evidence. Hosted CI execution is separate evidence.
