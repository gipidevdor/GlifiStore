# SQL logic and concurrent writer verification

GlifiStore uses an owned C++23 SQL logic test runner and selected SQL cases from
SQLite's public-domain Tcl tests. The original Tcl harness, TH3, dbsqlfuzz and
the original SLT C runner are not imported. The source selection, transformation
and licenses are recorded under `tests/sql_logic/`; raw upstream sources are
test fixtures, not build tools or runtime dependencies.

The runner and [concurrent writer tests](../../tests/concurrent_writer_tests.cpp)
exercise separate properties. SQL result comparisons do not verify transaction
scheduling or persistence. The [concurrent writer model](../spec/models/concurrent-table-writers.md)
and [SQL logic model](../spec/models/sql-logic-tests.md) were reviewed before code.

## Build and run

The normal test build enables the owned runner. `GLIFISTORE_SQLITE_REFERENCE` is
`AUTO` by default: use an available SQLite development library for additional
reference checks, with an explicit configure message if it is absent. Set `ON`
to require the reference, or `OFF` to build without SQLite. The installed engine
does not link SQLite in any mode.

SQLite must expose the hard-heap-limit API used by the bounded reference. CMake
checks compilation and linking rather than trusting the version number alone.
Some macOS SDKs hide this API: use a full SQLite development package, for example
the existing Homebrew installation with `-DCMAKE_PREFIX_PATH=/opt/homebrew/opt/sqlite`
(or `/usr/local/opt/sqlite` on Intel). If a previous configure cached SDK paths,
also select `SQLite3_INCLUDE_DIR` and `SQLite3_LIBRARY` for that installation.
`AUTO` disables an unavailable reference with a clear message; `ON` fails.

```sh
cmake --preset sanitizers -DGLIFISTORE_SQLITE_REFERENCE=ON
cmake --build --preset sanitizers
ctest --test-dir build -L sql_logic --output-on-failure --no-tests=error
ctest --test-dir build -R '^concurrent_writer$' --output-on-failure --no-tests=error
```

The `quick` profile includes the bounded SQL logic tests. Concurrent writer tests
also carry the `concurrency` label for the separate ThreadSanitizer profile.
Corpus provenance checks validate pinned source and transformed-script hashes;
missing or modified fixtures fail rather than silently reduce the campaign.

## SQL result contract

The supported SLT subset includes `statement ok`, `statement error` and `query`
records with integer/real/text columns and explicit sorting. Parse and validate
the whole bounded script before executing any record. Invalid/unknown directives,
unsupported SQL, setup errors and incorrect results are failures; they do not
automatically become skipped tests. Explicit engine conditions are counted, and
an empty or entirely skipped campaign fails.
The profile requires `----` even for an empty query result. SQLite runs with
bounded VM work, SQL/result sizes, a 64 MiB page/SQLite-heap budget and in-memory
temporary storage. Explicit TEMP schemas, PRAGMA and attached databases are
outside the supported reference profile; policy/resource failures cannot count
as a successful expected SQL error. The SQLite heap budget is local to this
single-reference test process and is not a whole-process GlifiStore memory bound.

Check column count and expected result cardinality. `rowsort` compares sorted
whole rows and retains duplicates. `nosort` checks the given sequence; use a
total SQL `ORDER BY` when that sequence is a semantic requirement. Explicit
`valuesort` compares flattened cells and intentionally relaxes associations.

## Concurrent writer boundary

Distinct transactions may prepare writes concurrently and both commit from the
same starting snapshot when their observed/written tables do not conflict.
Commit validates table dependencies and merges written tables into the latest
catalog. It retains other writers' committed tables and the reader's older snapshot.
Conflicting writers terminate with `conflict`; SQL is never silently retried.

The first increment is at table granularity. Different rows in one table still
conflict. One commit mutex continues to order generation assignment, persistence
and publication, and there is one file/WAL owner. This permits parallel write
preparation and disjoint-table commit admission; it does not add parallel WAL
writers, per-record MVCC, group commit or a demonstrated SQLite throughput gain.

Next increments need their own contracts and evidence: stable record identities,
per-record write sets and versions, snapshot-safe version reclamation, finer
dependency checks and a matched durability/isolation benchmark. Keep SQL logic,
concurrency schedules, fault injection and recovery as distinct evidence scopes.
