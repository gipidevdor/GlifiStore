# Native public SQL V3 cutover

The file-backed C++ API uses one V3 pager for opening, writing,
consolidation and recovery. The [publication model](../../../docs/spec/models/v3-public-sql-publication.md)
defines the transition. The predecessor snapshot file, catalog encoders,
fixed-offset patching, alternate pager and runtime options were retired.

## Checked results

- The [Release suite](release-tests.log) passed 81 tests on native macOS
  arm64, including public SQL integration, concurrent writers, injected V3
  faults, the typed reference fixtures and install layout.
- The [ASan and UBSan suite](verify-tests.log) passed 81 tests. The
  [installed consumer](verify-consumer.log) passed.
  [ThreadSanitizer](races-tests.log) passed 19 tests.
- The [bounded V3 file harness](paged-file-fuzz.log) completed 1,000
  iterations with ASan and UBSan. It checks admitted outcomes against a
  second open. The [archive hashes](fuzz-ARCHIVE_SHA256SUMS) identify
  the isolated instrumented engine and its dependencies. The
  [recorded command](fuzz-command.txt) includes the host runtime and bounds.
- [Static analysis](analyze-build.log) passed across all enabled native
  targets, including benchmark and harness sources.
- Public SQL rejected previous-format files before changing the main or WAL.
  The checked fixture includes independent writes, exact conflict and rollback,
  pinned readers, stable RowIds, a join after reopen, consolidated prefix
  reconstruction and a compound constraint after reopen.
- [Capacity evidence](../native-v3-sql-capacity-local-2026-12-11/README.md)
  records 1,000,000 rows and 30 columns in a single durable V3 table,
  with and without explicit consolidation. The extra row was rejected and
  exact results matched after rollback and reopen.

## Scope of verification

SQL open materializes the checked catalog. General mutations rebuild the
changed table's typed row graph. The exact unary BIGINT DELETE path copies
the touched directory and index paths. Content pages stay append-only.
Consolidation persists the prefix for reconstructing column segments in
memory and reuses the typed V3 row graph. Composite keys are checked by
the SQL catalog on recovery. Physical composite indexes and column
segments, streaming execution and durable reclamation remain open.

The [protected performance admission](performance-admission.log) is
inconclusive. Its fixed RSS input links the removed V2 encoder and checks
the prior wire bytes. The original cases and tolerances remain pinned.
The capacity observations do not qualify latency or RSS parity.

## Reproduce

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release
scripts/dev.sh verify
scripts/dev.sh races
scripts/dev.sh analyze
cmake -P scripts/check-documentation.cmake
```

[Source hashes](SOURCE_SHA256SUMS) · [Artifact hashes](SHA256SUMS)
