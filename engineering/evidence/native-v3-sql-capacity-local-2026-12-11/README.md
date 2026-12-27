# Native SQL V3 capacity witness

One million rows and 30 BIGINT columns in a single durable V3 table.
Both runs staged the exact fixture, committed all rows, checked rejection
of row 1,000,001, and compared the full-width point query with the fixture
oracle after private update, rollback and reopen. The count and point
digests matched across the unconsolidated and consolidated runs. Both
reopened their logical contents with an empty WAL.

| Durable mode | Rows committed | Main bytes | Peak RSS bytes | Commit s | Consolidate s | Reopen s |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Delta | 1,000,000 | 372,228,096 | 1,306,296,320 | 1.142 | | 0.960 |
| Consolidated | 1,000,000 | 372,293,632 | 1,546,518,528 | 0.866 | 0.152 | 1.112 |

The consolidation rows retain the native V3 record pages. The V3
descriptor records the exact consolidated prefix for reconstruction of
the SQL column segment. Each mode ran once. The figures describe process
and filesystem behavior on this local host. The fixture establishes
admission and exact recovery of this shape. It provides no performance
comparison with an external SQL engine.

Native macOS 27.2.1 (26B131), Mac16,3, Apple arm64, 16 GiB,
Apple Clang 21.0.0 (clang-2100.4.1.1), optimized Release and internal APFS.
The checked [source manifest](SOURCE_SHA256SUMS) pins the working source
over the recorded [base revision](base-revision.txt). The [archive hashes](ARCHIVE_SHA256SUMS)
pin the libraries from the [Release build](build-configuration.txt).
[Working diff paths](working-diff.txt).

- [Delta observation](delta.json), [native time log](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-v3-sql-capacity-local-2026-12-11/delta.time.log).
- [Consolidated observation](consolidated.json), [native time log](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-v3-sql-capacity-local-2026-12-11/consolidated.time.log).

## Reproduce

From the repository root, build the Release engine. Use a fresh private
scratch directory for the executable and databases. The external SQL
library satisfies the benchmark executable's link dependency. The two
commands run only GlifiStore.

[Recorded build and invocation commands](commands.txt).

[Artifact hashes](SHA256SUMS).
