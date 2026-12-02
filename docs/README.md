# Documentation

GlifiStore is an architectural prototype. Read the current specifications and
verification limits before depending on a behavior or database format.

## Start here

- [Project overview](../README.md)
- [Build, presets and installed-package example](development/building.md)
- [Published runtime guide and C++ API](https://gipidevdor.github.io/GlifiStore/api/),
  [local documentation preview](development/building.md#preview-the-runtime-guide-and-c-api)
  and [GitHub publication configuration](development/github-publication.md)
- [Contributing](../CONTRIBUTING.md) and [C++23 code style](development/code-style.md)
- [Mandatory C++23 rules and enforcement scope](development/cpp23-policy.md)
- [Efficient verification profiles and extended campaigns](development/verification.md)
- [Bounded complete-snapshot commit-cost experiment](development/commit-benchmark.md)
- [Support and reporting](../SUPPORT.md)

## Design and contracts

- [Concurrent table writers](spec/models/concurrent-table-writers.md) and
  [ADR 0013](adr/0013-concurrent-table-writers.md).
- [Documentation naming policy](spec/models/documentation-policy.md).
- [SQL logic testing and optional reference engine](development/sql-logic-testing.md).

- [Runtime architecture](doxygen/architecture.md),
  [database schema](doxygen/database-schema.md) and [file layout](doxygen/storage-format.md).
- [Architecture](architecture.md): target design and executable baseline.
- [C++ API, SQL subset and transaction semantics](spec/client-semantics-v1.md)
- [Incremental page-WAL format](spec/storage-v2.md)
- [Commit/recovery fault model and native interruption bounds](spec/snapshot-fault-model-v1.md)
- [Independent Foundation pager and buffer pool](spec/pager-foundation.md)
- [Exact decimal and Gregorian UTC scalar values](spec/scalars-v1.md)
- [SQL standard baseline and conformance limits](spec/sql-conformance.md)
- [Bounded concurrency and ownership](spec/concurrency-v1.md)
- [Operational states, modes and refinement obligations](spec/operational-model-v1.md)
- [macOS priority and native platform boundary](spec/models/platform-boundary.md)
- [ADR 0001: relational HTAP reset](adr/0001-relational-htap-reset.md)
- [ADR 0002: SQL standard and determinism](adr/0002-sql-standard-determinism.md)
- [ADR 0003: C++23 concurrency and publication](adr/0003-cpp23-concurrency.md)
- [ADR 0004: models before behavioural implementation](adr/0004-operational-models.md)
- [ADR 0005: isolated snapshot fault injection](adr/0005-snapshot-fault-injection.md)
- [ADR 0006 on buffer-pool replacement order](adr/0006-buffer-pool-replacement-order.md)
- [ADR 0029: Apple-only C++23 product](adr/0029-apple-only-product.md) and
  [native target admission](spec/models/apple-only-admission.md).
- [ADR 0007: historical platform-boundary decision](adr/0007-macos-first-platform-boundary.md).
- [ADR 0008: incremental fixed-page redo persistence](adr/0008-incremental-page-wal.md)
- [ADR 0009: macOS full synchronization request](adr/0009-macos-full-sync.md)
- [ADR 0012: admit only the current snapshot format](adr/0012-current-snapshot-format-only.md)
- [ADR 0014: transfer owned snapshot input](adr/0014-owned-snapshot-input.md)
- [ADR 0015: check native I/O paths, state and ranges](adr/0015-native-io-admission.md)
- [ADR 0016: fixed-width point updates through the v2 WAL](adr/0016-fixed-width-v2-point-update.md)
- [ADR 0017: coalesce data and first-root synchronization](adr/0017-v2-main-sync-coalescing.md)
- [ADR 0018: share immutable delta row blocks](adr/0018-shared-delta-row-blocks.md)
- [ADR 0019 — same-extent page access and commit](adr/0019-same-extent-page-commit.md)
- [ADR 0020 — batch fixed-width point edits](adr/0020-fixed-width-point-batches.md)
- [Template for new architectural decisions](adr/template.md)

## Planning and evidence

- [Roadmap](roadmap.md): planned milestones and acceptance criteria.
- [Capacity and performance baseline](spec/capacity-performance-targets.md): minimum
  reference, fivefold targets and remaining architecture gaps.
- [Paired comparison experiment](development/reference-comparison.md): paired native
  measurements with exact result checks.
- [Assurance approach](assurance.md): requirements, evidence and claim limits.
- [Generated verification status](status.md): requirements, gates and residual risks.
- [Machine-readable project record](../engineering/project.json)
- [Retained verification campaigns](../engineering/evidence/)
- [Committed source-tree verification](development/immutable-verification.md)
- [Changelog](../CHANGELOG.md) and [release process](development/releases.md)

## Project policies

- [Governance and maintainership](../GOVERNANCE.md)
- [Contributors](../CONTRIBUTORS.md)
- [Code of conduct](../CODE_OF_CONDUCT.md)
- [Security reporting and review boundaries](../SECURITY.md)
- [BSD 3-Clause license](../LICENSE)
