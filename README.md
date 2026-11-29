<div align="center">

# GlifiStore

### One database. Transactions and analytics.

An embedded relational HTAP database prototype.<br>
Written in C++23. Designed to run inside your application.

**C++23 · Embedded · Relational · HTAP**

[Architecture](docs/architecture.md) · [Roadmap](docs/roadmap.md) · [Verification status](docs/status.md)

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

**Engine.** A shared catalog, transactions and a bounded SQL subset: `CREATE TABLE`,
`INSERT`, `SELECT`, `UPDATE` and `DELETE`, with initial `SUM` and `COUNT` aggregates.
See the [API and transaction specification](docs/spec/client-semantics-v1.md) for
supported behavior and limits.

## Verification is part of the design

Requirements link to implementation and tests. Verification evidence is retained,
and known failures and limitations are documented.

The engineering process is inspired by **DO-178C** and described in the
[assurance plan](docs/assurance.md). GlifiStore is not certified, and no software
level/DAL has been assigned.

## macOS first

The first complete functional milestone targets macOS, covering foundations, SQL,
transactions, hybrid storage and optimization. Windows, Linux and ARM64 remain
architectural targets with further native verification required.

The [verification status](docs/status.md) separates implemented work from verified
results and open gates. The [roadmap](docs/roadmap.md) describes the remaining
milestones.

## Build and explore

Use CMake 3.25 or later and a compiler with a C++23 standard library, including
`std::expected`. The database, build tools and native tests are written in C++23.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

No external runtime libraries are required beyond the C++ runtime and operating
system APIs.

---

[Architecture](docs/architecture.md) · [API and transactions](docs/spec/client-semantics-v1.md) ·
[`.gsdb` format](docs/spec/storage-v1.md) · [Contributing](docs/development/code-style.md)

Licensed under [BSD 3-Clause](LICENSE).
