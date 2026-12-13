# Documentation

GlifiStore is an architectural prototype. Read the current specifications and
verification limits before depending on a behavior or database format.

## Start here

| If you want to… | Read |
| --- | --- |
| Create, reopen, join, and consolidate a V3 database | [First SQL and C++ session](doxygen/using-glifistore.md) and [build prerequisites](development/building.md). |
| Embed GlifiStore and handle results or errors | [Installed-package example](../examples/quickstart/README.md), [public C++ reference](https://gipidevdor.github.io/GlifiStore/api/) and [client contract](spec/client-semantics-v1.md). |
| Understand a query, snapshot or writer conflict | [Runtime architecture](doxygen/architecture.md) and [concurrent transactions](spec/models/concurrent-table-writers.md). |
| Design a table or choose how it stores rows | [Database schema and placement](doxygen/database-schema.md) and [SQL conformance](spec/sql-conformance.md). |
| Understand file layout, commit order or recovery | [File format and recovery](doxygen/storage-format.md), [storage V3](spec/storage-v3.md) and the [native recovery model](spec/models/v3-file-foundation.md). |
| Distinguish the live engine from the target architecture | [Architecture](architecture.md) and [cutover gates](roadmap.md#final-integration-gates). |
| Verify a change | [Verification profiles](development/verification.md), [status and residual risks](status.md) and [retained evidence](../engineering/evidence/). |
| Generate Doxygen or preview the website | [Local documentation preview](development/building.md#preview-the-runtime-guide-and-c-api) and [GitHub publication](development/github-publication.md). |

- [Project overview](../README.md)
- [Contributing](../CONTRIBUTING.md) and [C++23 code style](development/code-style.md)
- [Mandatory C++23 rules and enforcement scope](development/cpp23-policy.md)
- [Support and reporting](../SUPPORT.md)

## Design and contracts

- [Concurrent table writers](spec/models/concurrent-table-writers.md) and
  [ADR 0013](adr/0013-concurrent-table-writers.md).
- [Documentation naming policy](spec/models/documentation-policy.md).
- [SQL logic testing and optional reference engine](development/sql-logic-testing.md).
- [C++ API, SQL subset and transaction semantics](spec/client-semantics-v1.md)
- [Paged file and redo WAL format](spec/storage-v3.md)
- [V3-only storage decision](adr/0048-v3-sql-cutover.md)
- [Exact decimal and Gregorian UTC scalar values](spec/scalars-v1.md)
- [SQL standard baseline and conformance limits](spec/sql-conformance.md)
- [Bounded concurrency and ownership](spec/concurrency-v1.md)
- [Operational states, modes and refinement obligations](spec/operational-model-v1.md)
- [Native platform boundary](spec/models/platform-boundary.md) and
  [Apple target admission](spec/models/apple-only-admission.md)
- [Architecture decision records](adr/README.md)

## Planning and evidence

- [Roadmap](roadmap.md): planned milestones and acceptance criteria.
- [Capacity and performance baseline](spec/capacity-performance-targets.md): minimum
  reference, fivefold targets and remaining architecture gaps.
- [Paired comparison experiment](development/reference-comparison.md): paired native
  measurements with exact result checks.
- [Historical V3 comparison and algorithm review](../engineering/evidence/native-v3-cross-paths-local-2026-12-12/README.md)
- [Cold V3 SQL reads with demand paging](../engineering/evidence/native-v3-paged-reads-local-2026-12-12/README.md)
- [Paged V3 primary-key reads, erasure and compound validation](../engineering/evidence/native-v3-paged-keys-2026-12-13/README.md)
- [Paged V3 sort candidates and reclamation census](../engineering/evidence/native-v3-paged-sort-census-2026-12-13/README.md)
- [Durable V3 snapshots and column execution](../engineering/evidence/native-v3-durable-page-execution-local-2026-12-12/README.md)
- [Bounded V3 commit-cost experiment](development/commit-benchmark.md)
- [Assurance approach](assurance.md): requirements, evidence and claim limits.
- [Machine-readable project record](../engineering/project.json)
- [Committed source-tree verification](development/immutable-verification.md)
- [Changelog](../CHANGELOG.md) and [release process](development/releases.md)

## Project policies

- [Governance and maintainership](../GOVERNANCE.md)
- [Contributors](../CONTRIBUTORS.md)
- [Code of conduct](../CODE_OF_CONDUCT.md)
- [Security reporting and review boundaries](../SECURITY.md)
- [BSD 3-Clause license](../LICENSE)
