# <img src="docs/assets/glifistore-wordmark.svg" width="246" alt="GlifiStore">

**Embedded database for macOS.** GlifiStore runs SQL inside your C++23
application. Each query sees a single snapshot across recent writes and
consolidated columns.

This relational engine is an architectural prototype for native macOS.
The [SQL subset](docs/spec/client-semantics-v1.md#sql-subset),
[resource limits](docs/spec/client-semantics-v1.md#scope-limits) and
[file format](docs/spec/storage-v3.md) can change.

[Website](https://gipidevdor.github.io/GlifiStore/) ·
[Documentation](docs/README.md) ·
[C++ API](https://gipidevdor.github.io/GlifiStore/api/group__cpp__api.html) ·
[Architecture book](https://gipidevdor.github.io/GlifiStore/api/architecture_book.html)

## Run a query

From the repository root, use CMake 3.25 or later, a C++23 toolchain with
`std::expected` and the [pinned formatter](docs/development/building.md#requirements).

```sh
cmake --preset release
cmake --build --preset release --target glifistore
```

With no file argument, the CLI opens a fresh database in memory. Give it
one statement per line.

```sh
build/glifistore <<'SQL'
CREATE TABLE readings (id BIGINT PRIMARY KEY, amount BIGINT) STORAGE HYBRID;
INSERT INTO readings VALUES (1, 42), (2, 58);
SELECT COUNT(*), SUM(amount) FROM readings;
SQL
```

The CLI prints the row count (`2`) and the sum (`100`), separated by a tab.

To keep the data, run `build/glifistore readings.gsdb` with a fresh path.
When moving a closed database, keep `readings.gsdb` and its write-ahead
log `readings.gsdb.wal` together, even when the log is empty.
The [first session](https://gipidevdor.github.io/GlifiStore/api/usage_guide.html)
walks through commit, reopen, a join and manual consolidation.

## Embed the engine

[Install the CMake package](docs/development/building.md#use-the-package-in-an-application),
link `GlifiStore::Engine` and include `<glifistore/database.hpp>`. The
[working example](examples/quickstart/main.cpp) binds two inserts, commits
them and checks the result of a query.

- Use [`prepare()`](docs/spec/client-semantics-v1.md#preparation-and-reuse)
  to parse SQL once. Each execution binds its own values against the visible catalog.
- Use [`query_pages()`](docs/spec/client-semantics-v1.md#ownership-and-failures)
  to read a completed result in batches. SQL result limits still apply.
- Check every `Result<T>`. After an [indeterminate commit](docs/spec/client-semantics-v1.md#restore-drill-and-reconciliation),
  release all handles, reopen the file pair and reconcile the outcome before retrying.

## Develop and verify

To finish the Release build above and run its tests, use the same preset.

```sh
cmake --build --preset release
ctest --preset release
```

The [build guide](docs/development/building.md) covers Debug builds and
[verification profiles](docs/development/verification.md). The presets
share `build/`. Reconfigure before switching profiles.

See [how the engine works](docs/architecture.md), the
[native measurements](docs/development/reference-comparison.md) and
[open work](docs/roadmap.md). The [verification record](docs/status.md)
documents the evidence and its limits. Platform durability qualification
remains open. The [assurance process](docs/assurance.md) confers no certification.

---

Created and maintained by [Giacomo Picchiarelli](https://github.com/gipidevdor).
Licensed under [BSD 3-Clause](LICENSE).

[Contribute](CONTRIBUTING.md) · [Support](SUPPORT.md) · [Security](SECURITY.md) ·
[Changelog](CHANGELOG.md) · [Project policies](docs/README.md#project-policies) ·
[llms.txt](https://gipidevdor.github.io/GlifiStore/llms.txt)
