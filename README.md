<div align="center">

# GlifiStore

### One database. Transactions and analytics.

An embedded relational HTAP database prototype.<br>
Written in C++23. Designed to run inside your application.

**C++23 · Embedded · Relational · HTAP**

[![Native verification](https://github.com/gipidevdor/GlifiStore/actions/workflows/native.yml/badge.svg?branch=main)](https://github.com/gipidevdor/GlifiStore/actions/workflows/native.yml)
[![License: BSD 3-Clause](https://img.shields.io/badge/License-BSD_3--Clause-blue.svg)](LICENSE)

[C++ documentation](https://gipidevdor.github.io/GlifiStore/) · [Architecture](docs/architecture.md) · [Roadmap](docs/roadmap.md) · [Verification status](docs/status.md)

</div>

---

## Built to live inside your application

GlifiStore explores transactional and analytical workloads in the same local
database, with one catalog, one transaction authority and an explicit, versioned
binary format. HTAP stands for hybrid transactional and analytical processing.

Data lives in a `.gsdb` file, with a separate write-ahead log (WAL) for recovery.
There is no database server to administer or external service to start.

**GlifiStore is an architectural prototype under active development.** The
repository contains initial implementations and native tests. The complete HTAP
engine, performance targets and durability qualification remain open work.

The [capacity and performance baseline](docs/spec/capacity-performance-targets.md) sets
the minimum capacity and performance direction, with fivefold stretch targets on
declared dimensions and workloads. Current implementation limits and measured results remain separate
from those targets.

## Rows for writes. Columns for scans.

The target architecture combines a row delta for recent writes with immutable
column segments for consolidated data. A shared snapshot provides a consistent
view across both representations.

The current prototype demonstrates manual consolidation and snapshot visibility
using immutable whole-catalog generations. Background consolidation, record-level
MVCC, optimized scans and automatic storage placement remain planned.

```sql
CREATE TABLE invoices (
    id       BIGINT PRIMARY KEY,
    customer BIGINT,
    amount   DOUBLE
) STORAGE HYBRID;
```

`ROW`, `COLUMN` and `HYBRID` record each table's storage intent; they do not imply
completed physical optimizations. `AUTO` is reserved and currently rejected.

## Three components. One engine.

**Grammar.** EBNF analysis, generated C++ metadata and the SQL frontend.

**Storage.** Checked binary codecs, experimental snapshot/WAL persistence and an
independent pager and buffer pool. Pager integration with the SQL engine is pending.

**Engine.** A shared catalog and transactions support `CREATE TABLE`, `INSERT`,
`SELECT`, `UPDATE` and `DELETE`. SELECT supports `SUM`, `COUNT`,
ordering by projected names and aliases, and `OFFSET` / `FETCH` pagination.
See the [API and transaction specification](docs/spec/client-semantics-v1.md) for
supported behavior and limits.

**Parallel work.** One bounded worker pool per database supports explicit
consolidation. C++ options also enable SELECT input materialization and one
consolidation batch spanning multiple tables.

## Verification is part of the design

Requirements link to implementation and tests. Verification evidence is retained,
and known failures and limitations are documented.

The [mandatory C++23 policy](docs/development/cpp23-policy.md) requires checked
`std::expected` results for recoverable errors, explicit ownership and documented
concurrency contracts. Compiler diagnostics and scoped source checks block builds
that violate their enforced rules; sanitizer campaigns exercise runtime behavior.

The engineering process is inspired by **DO-178C** and described in the
[assurance plan](docs/assurance.md). GlifiStore is not certified, and no software
level/DAL has been assigned.

## macOS first

The first complete functional milestone targets macOS, covering foundations, SQL,
transactions, hybrid storage and optimization. Current profiling and optimization
prioritize macOS; retained local execution evidence is from macOS arm64.

The portable engine and one `.gsdb` format share an explicit native platform
boundary. Linux and Windows remain future qualification targets, alongside macOS
x86_64. ARM64 and x86_64 describe processor architectures, not operating systems.
Builds currently require native execution of the build tools; cross-compilation
and cross-architecture qualification remain open.

The [verification status](docs/status.md) separates implemented work from verified
results and open gates. The [roadmap](docs/roadmap.md) describes the remaining
milestones.

## Build and explore

Use CMake 3.25 or later and a compiler with a C++23 standard library, including
`std::expected`. The database, build tools and native tests are written in C++23.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure
```

No external runtime libraries are required beyond the C++ runtime and operating
system APIs.

The [build guide](docs/development/building.md) covers CMake presets, sanitizers,
installation and [CLI transaction sessions](docs/development/building.md#use-the-cli).
The [standalone C++23 example](examples/quickstart/) uses the installed package.

## Participate

Read the [contribution guide](CONTRIBUTING.md) to build, test and propose changes.
Use the [issue forms](https://github.com/gipidevdor/GlifiStore/issues/new/choose) for
reproducible bugs and feature proposals, and the [support guide](SUPPORT.md) for
questions. Report suspected vulnerabilities through the private channel in
[SECURITY.md](SECURITY.md).

Project decisions and maintainer responsibilities are described in
[governance](GOVERNANCE.md). Participation follows the [code of conduct](CODE_OF_CONDUCT.md).
See the [changelog](CHANGELOG.md), [release process](docs/development/releases.md)
and [documentation index](docs/README.md) for the wider project context.

## Contributors

**[Giacomo Picchiarelli](https://github.com/gipidevdor)** — maintainer and contributor.
See [CONTRIBUTORS.md](CONTRIBUTORS.md) for project credits.

---

[Architecture](docs/architecture.md) · [API and transactions](docs/spec/client-semantics-v1.md) ·
[`.gsdb` format](docs/spec/storage-v2.md) · [Contributing](CONTRIBUTING.md)

Licensed under [BSD 3-Clause](LICENSE).
