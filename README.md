# <img src="docs/assets/glifistore-wordmark.svg?v=flat-g" width="280" alt="GlifiStore">

Embedded relational database for macOS, implemented in C++23.

[Architecture book](docs/doxygen/book.md) · [First SQL and C++ session](docs/doxygen/using-glifistore.md) · [SQL features](docs/spec/sql-conformance.md) · [Architecture](docs/architecture.md) · [Performance](https://gipidevdor.github.io/GlifiStore/api/performance.html) · [Published API](https://gipidevdor.github.io/GlifiStore/api/)

<p align="center">
<img src="docs/assets/one-gesture-hero.png" width="520" alt="A continuous frame with three inner planes: the GlifiStore visual identity.">
</p>

GlifiStore provides a bounded SQL subset with inner, outer, cross and
correlated lateral joins, snapshot transactions, and manual consolidation
under one catalog. File-backed SQL uses the V3 paged format and one redo WAL
through a private Darwin layer.

**Architectural prototype.** Native macOS is the current build target. Complete
HTAP functionality, other Apple platforms and Swift packaging remain open work.
See the [current behavior and limits](docs/spec/client-semantics-v1.md).

## Transactions and storage

Recent row changes and consolidated column data share snapshot visibility.
Disjoint-table transactions can overlap and both commit when their dependencies
permit. The V3 owner serializes file access and publication of typed pages and
catalog roots. Reopen validates the root, replays a pending WAL when required,
and loads table pages on demand.
Keep the `.gsdb` file and its companion `.gsdb.wal` together when copying
or moving a closed database, including an empty WAL.
Explicit reclamation makes eligible unreachable pages available for reuse.
[File format and recovery](docs/doxygen/storage-format.md)

```sql
CREATE TABLE readings (
    id      BIGINT PRIMARY KEY,
    amount  BIGINT
);

INSERT INTO readings VALUES (1, 42), (2, 58);

SELECT COUNT(*) AS n, SUM(amount) AS total
FROM readings;
```

Follow the [first session](docs/doxygen/using-glifistore.md) to commit, reopen,
join and consolidate from the CLI, then use an installed C++ client with bound values.
[API and transaction contract](docs/spec/client-semantics-v1.md)

## Performance choices

Start with `Database::open(path)` and the [V3 runtime defaults](docs/architecture.md#v3-runtime-defaults).
Use a file for commit, recovery and space measurements. Each `:memory:` open
creates an independent in-memory database.

| Workload | How to run it |
| --- | --- |
| Repeated lookups and writes | Keep SQL text stable and bind values to `?`. Each thread can cache one eligible parse on an exact byte match. Each call binds its own values against the visible catalog. The API exposes binding without a reusable prepared statement handle. |
| Analytical scans | After a load, call `consolidate()` or run `.consolidate` explicitly for COLUMN or HYBRID tables. Time this step separately, then repeat the same query against the new snapshot and check the result. |
| Large results | `query()` returns all rows together. `query_pages()` retains the completed result. Release each owned `next()` batch before pulling another to bound the delivered rows kept in memory. File-backed results can use private scratch. |
| File maintenance | After older transactions finish, use `reclaim_pages()` for future page reuse or `release_unreachable_space()` to request sparse holes. Both preserve logical file length. The submitted page count includes existing holes, so measure allocated disk blocks to check physical savings. |

## Capacity and measurements

The current SQL envelope admits up to 1,000,000 stored rows per table and
30,000,000 stored cells across the catalog, subject to the 320 MiB logical
catalog limit and separate file, WAL, and statement limits. Native campaigns
exercise a table of 1,000,000 rows and 30 BIGINT columns in both the delta and
consolidated layouts. The comparison records commit, reopen, query latency,
peak RSS, disk usage, concurrency, and native process CPU, I/O and energy
attribution by layout and workload. The comprehensive campaign also verifies
a client-partitioned 17 GiB logical TEXT payload on a 16 GiB Mac.
[Capacity contract](docs/spec/capacity-performance-targets.md) ·
[Performance baseline](docs/doxygen/performance.md) ·
[Native comparison](docs/development/reference-comparison.md)

## Native macOS

Native file ownership, full file synchronization and selected CPU kernels live
behind a private Darwin boundary. The engine stays in C++23. Native optimization
requires exact result checks and complete-workload measurements; opt-in Metal
experiments do not imply automatic GPU execution.

The product is Apple-only. Intel macOS needs its own native campaign. Other Apple
operating systems, simulators, Catalyst and XCFramework delivery need explicit
admission and verification before support is claimed.
[Apple-only decision](docs/adr/0029-apple-only-product.md) ·
[Native optimization](docs/development/macos-optimization.md) · [Roadmap](docs/roadmap.md)

## Build

Use CMake 3.25+, a C++23 toolchain with `std::expected`, and the pinned formatter.
The [build guide](docs/development/building.md) covers setup, sanitizers,
installation and CLI sessions.

Use the optimized Release preset for performance measurements. The configure
presets share the `build/` directory, so reconfigure before switching profiles.

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release --output-on-failure
```

For development with Debug checks, use the following commands.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure
```

[Installed C++ example](examples/quickstart/) ·
[Documentation index](docs/README.md) · [Verification profiles](docs/development/verification.md)

## Verification and contributions

The [verification status](docs/status.md) connects requirements to implementation,
tests, evidence and remaining risks. The
[engineering process](docs/assurance.md) is inspired by DO-178C; GlifiStore is not
certified and no software level/DAL has been assigned. Current performance and
durability targets remain separate from measured, qualified results.

Created and maintained by **[Giacomo Picchiarelli](https://github.com/gipidevdor)**.
[Contribute](CONTRIBUTING.md), [report an issue](https://github.com/gipidevdor/GlifiStore/issues/new/choose)
or read the [support](SUPPORT.md), [security](SECURITY.md) and [governance](GOVERNANCE.md)
guides. Participation follows the [code of conduct](CODE_OF_CONDUCT.md).

[Contributors](CONTRIBUTORS.md) · [Changelog](CHANGELOG.md) ·
[Brand](docs/brand.md) · Licensed under [BSD 3-Clause](LICENSE).
