# Changelog

This file records notable changes to the current relational HTAP prototype.
Repository commits and this changelog are not evidence of release acceptance.
Versioning and release review are described in the
[release process](docs/development/releases.md).

## Unreleased

### Added

- An external capacity/performance reference, explicit fivefold stretch targets and
  an optional C++23 paired bulk-insert/aggregate comparison with exact result checks.
- A bounded 10,000-column capacity suite covering rejection, mixed storage,
  projection/ordering, canonical codec roundtrip and persistent reopen.
- Concurrent disjoint-table writer commits with observed-table validation, bounded
  dependency tracking and preserved older snapshots; persistence remains ordered.
- An owned C++23 SQL logic test runner, selected public-domain reference engine SQL cases,
  pinned corpus provenance and optional test-only reference engine reference comparisons.

- Opt-in parallel SELECT input materialization and catalog-wide consolidation
  on one shared bounded executor, with native reference measurements.
- Apple-only product admission, a single owning Darwin VFS backend, explicit
  rejection of non-Apple builds and a bounded source rule for native dependencies.
- Isolated native VFS fault tests for snapshot commits and interrupted recovery,
  with exact old/new generation and payload oracles and SQL integration checks.
- An opt-in C++23 commit-cost experiment for raw snapshots, staged transaction
  commits and complete SQL execution at bounded catalog sizes.
- `SELECT` ordering by projected columns and aliases, with `NULLS FIRST` / `LAST`
  and `OFFSET` / `FETCH` pagination.
- Explicit transactions and bounded input in the CLI, with commit, rollback and
  persistent process tests.
- Exact-size caller-owned page reads through `PageFile::read_into()`.
- Prior operational-model requirements and source-derived component state/mode
  specifications, with explicit invariants, refinement and remaining proof obligations.
- Efficient quick/full/race verification profiles, independent public-header checks,
  fixed-seed properties, scoped static analysis, bounded fuzzers and isolated
  per-executable coverage reports; extended scheduled/manual CI campaigns.
- Bounded immutable snapshot publication, SPSC ownership channels and a persistent
  column-consolidation executor with explicit worker limits and completion lifetime.
- Mandatory C++23 source policy, fatal compiler warnings, expected-result compile
  probes and separate ASan/UBSan and ThreadSanitizer verification configurations.
- Contribution, conduct, governance, support and security policies.
- GitHub issue forms, a pull request template and code ownership.
- Pinned GitHub Actions, bounded CI verification, retained verification logs and
  scheduled action dependency updates.
- Reusable CMake presets, a standalone C++23 quickstart and an installed-package
  consumer check.
- A documentation index, an architectural decision template and a release checklist
  with explicit compatibility and evidence requirements.
- Categorized GitHub release-note generation and private vulnerability reporting.

### Changed

- Table schemas, expanded projections and ORDER BY keys admit up to 10,000
  columns/keys, five times reference engine's documented default column count. Other
  row/cell/text/catalog limits remain unchanged; older readers reject wider schemas.
- Recursive SQL expressions borrow stable leaf values during comparisons and
  aggregation. Results and prepared writes keep owning values.
- File commits can reserve the catalog payload at its validated size. In-memory
  commits reuse validation for the same private catalog.
- SELECT borrows consolidated columns and row deltas by default. GROUP BY borrows
  key cells, and an unfiltered global `COUNT(*)` uses the logical row count.
- Statement validation and in-memory commits count canonical catalog bytes
  without building a serialized payload.
- Snapshot checksums share the incremental table-based CRC32C implementation and
  typed little-endian codecs, preserving the existing on-disk representation.
- The buffer pool stages and verifies the replacement page before writing a dirty
  victim. The catalog codec copies counted text in bulk and checks minimum
  segment sizes before allocating decoded rows and columns.
- SELECT borrows immutable catalogs and delta-only rows; UPDATE stages assigned
  values and consolidation moves private delta cells into independent columns.
- `Row::get<T>` returns an expected borrowed const reference, reporting invalid
  indexes and type mismatches through the normal error channel.
- The README and GitHub project description now describe the relational HTAP
  prototype in English.
- Native formatting includes the example sources.

### Baseline and compatibility

- The current CMake project version is `0.1.0`; this does not represent a published
  stable relational release.
- The C++23 relational prototype replaces the former key-value implementation.
  Its API, CLI and persistence formats are intentionally incompatible with that
  implementation; see [ADR 0001](docs/adr/0001-relational-htap-reset.md).
- The baseline includes a bounded SQL subset, immutable catalog snapshots,
  experimental snapshot/WAL persistence, manual delta/column consolidation and an
  independent Foundation pager. See [verification status](docs/status.md) for
  tested scope and remaining work.
- Full HTAP functionality, performance targets, durable platform qualification and
  certification remain unestablished.
