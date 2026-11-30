# <img src="docs/assets/glifistore-wordmark.svg?v=flat-g" width="280" alt="GlifiStore">

Embedded relational database for macOS, implemented in C++23.

[Documentation](https://gipidevdor.github.io/GlifiStore/api/) · [Build guide](docs/development/building.md) · [Architecture](docs/architecture.md) · [Verification status](docs/status.md)

<p align="center">
<img src="docs/assets/one-gesture-hero.png" width="520" alt="A continuous frame with three inner planes: the GlifiStore visual identity.">
</p>

GlifiStore provides a bounded SQL subset, snapshot transactions and manual
consolidation under one catalog and transaction authority. The implementation
uses a private Darwin layer and a checked, versioned binary format.

**Architectural prototype.** Native macOS is the current build target. Complete
HTAP functionality, other Apple platforms and Swift packaging remain open work.
See the [current behavior and limits](docs/spec/client-semantics-v1.md).

## Transactions and storage

The target architecture brings recent row changes and consolidated column data
into the same snapshot. The current prototype supports snapshot transactions and
manual consolidation. Disjoint-table writers can prepare changes concurrently;
commit and WAL publication remain ordered by one authority.

```sql
CREATE TABLE readings (
    id      BIGINT PRIMARY KEY,
    amount  BIGINT
);

INSERT INTO readings VALUES (1, 42), (2, 58);

SELECT COUNT(*) AS n, SUM(amount) AS total
FROM readings;
```

Use the supported SQL subset through the C++ API or local CLI. The
[API and transaction contract](docs/spec/client-semantics-v1.md) records exact
semantics, ownership and current limits.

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

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure
```

[Installed C++ example](examples/quickstart/) ·
[Verification profiles](docs/development/verification.md) · [Documentation index](docs/README.md)

## Verification and contributions

Requirements link to implementation, tests, evidence and remaining risks. The
[engineering process](docs/assurance.md) is inspired by DO-178C; GlifiStore is not
certified and no software level/DAL has been assigned. Current performance and
durability targets remain separate from measured, qualified results.

Created and maintained by **[Giacomo Picchiarelli](https://github.com/gipidevdor)**.
[Contribute](CONTRIBUTING.md), [report an issue](https://github.com/gipidevdor/GlifiStore/issues/new/choose)
or read the [support](SUPPORT.md), [security](SECURITY.md) and [governance](GOVERNANCE.md)
guides. Participation follows the [code of conduct](CODE_OF_CONDUCT.md).

[Contributors](CONTRIBUTORS.md) · [Changelog](CHANGELOG.md) ·
[Brand](docs/brand.md) · Licensed under [BSD 3-Clause](LICENSE).
