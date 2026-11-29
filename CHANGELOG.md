# Changelog

This file records notable changes to the current relational HTAP prototype.
Repository commits and this changelog are not evidence of release acceptance.
Versioning and release review are described in the
[release process](docs/development/releases.md).

## Unreleased

### Added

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
