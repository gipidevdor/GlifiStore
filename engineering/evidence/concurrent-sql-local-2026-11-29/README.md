# Concurrent table writers and SQL logic verification — 2026-11-29

Scope: **GFS-TX-TABLE-001**, **GFS-SQL-VERIFY-001**, **GFS-TX-001** and hazards
**GFS-HAZ-001/003/004/005**. Native macOS arm64 evidence only. No gate is closed,
and no performance, record-level MVCC, physical durability or certification claim
follows from this campaign.

## Configuration and provenance

The implementation was developed in an isolated checkout while another task
changed the shared engine/persistence sources. The models and decision recorded
in ADR 0013 preceded code. The branch was then rebased onto committed storage
revision `84ce243` and completed capacity baseline `5b042d9`, preserving the
validated-catalog-extent optimization from `919fb9a`. The final source manifest
identifies checked source bytes. [Environment](environment.log) records the OS,
compiler, CMake and SQLite reference versions.
The final integration also retains metadata/workflow revision `9398a28`; its
comparison option is combined with the independent SQL logic reference option.

The owned runner imports no original SLT C code, Tcl harness, TH3 or dbsqlfuzz.
Four exact public-domain SQLite Tcl sources and transformed test provenance are
retained in [the corpus](../../../tests/sql_logic/README.md). There are 264 script
records and 157 query assertions: 161 records/93 queries selected from SQLite and
103 records/64 queries written for this project. These counts include setup
statements and do not represent 264 independent upstream tests.

## Executed checks

- **42/42 ASan/UBSan CTest checks passed** against the integrated page-WAL v2
  baseline; [log](tests-sanitizers.log). This includes the existing fault suite
  and macOS synchronization contracts.
- **6/6 ThreadSanitizer checks passed** in a separate configuration using the
  same reusable build tree; [log](tests-tsan.log).
- Concurrent writers: same-snapshot disjoint tables in memory/file modes,
  same-table conflicts, cross-table read dependencies, failed absent reads,
  creation races, change-and-revert, statement atomicity, bounded observation
  sets, combined catalog admission, consolidation, retained snapshots and reopen.
  Four writer threads each commit 12 synchronized rounds without retries.
- **52 injected returned-error recovery cases passed**: 26 before/after I/O
  boundaries each for stale disjoint merge and unchanged-generation guarded
  publication. Reopen preserves the acknowledged first writer and either all or
  none of the second writer; repeated reopen is stable and retires WAL. Each
  disposable main file is below 2 MiB and removed per case. [Counts](writer-fault-boundaries.log).
- The five common scripts pass against both GlifiStore and SQLite 3.54.1, with
  **149 query assertions per engine and zero skips**. Expected results remain
  independently specified in the scripts. [Per-file counts](reference-records.log).
- **8/8 SQL logic checks passed with SQLite disabled**; the runner's binary
  dependencies contain no SQLite library. [Tests](tests-no-sqlite.log),
  [linkage](no-sqlite-linkage.log).
- The macOS SDK's hidden hard-heap API was rejected at the requested-reference
  capability check. A full development library/header pair was then selected;
  [negative check](reference-sdk-negative.log), [configure](configure-sanitizers.log).
- Installed CMake consumer passed; [log](install-consumer.log). Pinned formatter
  21.1.8 checked 65 native files in both write/check modes; [log](format.log).
  Workflow lint and whitespace checks passed.
- The combined CI configuration additionally builds and passes the existing
  SQLite comparison smoke check while the SQL logic reference is enabled;
  [log](tests-combined-ci.log). This smoke check is not a performance result.

Commands include:

```sh
cmake --preset sanitizers -DGLIFISTORE_SQLITE_REFERENCE=ON \
  -DSQLite3_INCLUDE_DIR=/opt/homebrew/opt/sqlite/include \
  -DSQLite3_LIBRARY=/opt/homebrew/opt/sqlite/lib/libsqlite3.dylib
cmake --build --preset sanitizers
ctest --preset sanitizers --no-tests=error
cmake --preset tsan -DGLIFISTORE_SQLITE_REFERENCE=ON
cmake --build --preset tsan
ctest --preset tsan --no-tests=error
cmake -DBUILD_DIR=build -P scripts/verify-install.cmake
```

The selected SQLite cache paths persist when changing presets. The `OFF` check
reconfigured the same tree and built the runner without its optional adapter.
No reference library is added to the installed database engine.

## Retained corrections and residual limits

Initial compilation caught a missing dependent `template` qualifier in a native
test; [first build](build-first.log). Initial corpus execution caught an unquoted
reserved fixture name; [first SQL run](tests-sql-first.log). Integration caught a
duplicate private working-state declaration; [integration build](build-integration-first.log).
All were corrected before the successful checks above. Review also tightened the
runner's explicit empty-query separator, SQLite TEMP-schema denial, infrastructure
error classification, progress callback lifetime and hard/soft heap-limit restore;
these have native self-tests.

Table revisions are transient and excluded from persistence codecs. Same-table
writers, including different rows, still conflict. Generation assignment, merge,
encoding, WAL/main-file I/O and publication remain ordered by one commit authority.
An unchanged-generation commit reuses its candidate with an owning restoration
guard; stale disjoint merges still copy the current catalog. There is no measured
SQLite throughput advantage, group commit or simultaneous WAL writers.

The SQL runner deliberately supports a bounded SLT subset; unknown directives
fail, explicit conditions are counted and empty/all-skipped runs fail. Real values
use three-decimal SLT formatting and text uses its lossy canonical form; native
typed/precision tests remain necessary. SQLite dialect differences do not override
SQL:2023. Resource controls bound SQLite allocations/VM work under the selected
configuration, not total process memory or arbitrary OS behavior.

Returned I/O failures preserve the kernel cache. This campaign does not qualify
physical power loss, all allocation/syscall failures, every schedule, all platforms
or structural coverage. Models and reviewer checks are not a formal refinement
proof or qualified independent verification.
