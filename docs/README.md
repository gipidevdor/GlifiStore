# Documentation

GlifiStore is an architectural prototype. Read the current specifications and
verification limits before depending on a behavior or database format.

## Start here

| If you want to… | Read |
| --- | --- |
| Study the architecture from first principles, with derivations, figures and native evidence | [GlifiStore architecture book](doxygen/book.md) ([rendered book](https://gipidevdor.github.io/GlifiStore/api/architecture_book.html)). |
| Create, reopen, join, and consolidate a V3 database | [First SQL and C++ session](doxygen/using-glifistore.md) and [build prerequisites](development/building.md). |
| Embed GlifiStore and handle results or errors | [Installed-package example](../examples/quickstart/README.md), [public C++ reference](https://gipidevdor.github.io/GlifiStore/api/) and [client contract](spec/client-semantics-v1.md). |
| Understand a query, snapshot or writer conflict | [Runtime architecture](doxygen/architecture.md) and [concurrent transactions](spec/models/concurrent-table-writers.md). |
| Design a table, write a join, or choose how rows are stored | [Database schema and placement](doxygen/database-schema.md) and [SQL features and limits](spec/sql-conformance.md). |
| Pull a result in batches or understand a spill to disk | [Client contract](spec/client-semantics-v1.md) and [paged statement results](spec/models/v3-paged-statement-results.md). |
| Understand file layout, commit order or recovery | [File format and recovery](doxygen/storage-format.md), [storage V3](spec/storage-v3.md) and the [native recovery model](spec/models/v3-file-foundation.md). |
| Check paging coverage and remaining integration work | [Architecture](architecture.md) and [integration gates](roadmap.md#final-integration-gates). |
| Compare delta and consolidated layouts on macOS | [Performance guide](doxygen/performance.md), [published performance report](https://gipidevdor.github.io/GlifiStore/api/performance_results.html) and [capacity profile](spec/capacity-performance-targets.md). |
| Verify a change | [Verification profiles](development/verification.md), [status and residual risks](status.md) and [retained evidence](../engineering/evidence/). |
| Generate Doxygen or preview the website | [Local documentation preview](development/building.md#preview-the-runtime-guide-and-c-api) and [GitHub publication](development/github-publication.md). |

[Latest native qualification](../engineering/evidence/native-v3-checked-owner-ranges-2026-12-26/README.md) · [Full data tables](../engineering/evidence/native-v3-checked-owner-ranges-2026-12-26/results.md).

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
- [Checked reads and reusable SELECT bindings](spec/models/v3-paged-table-read.md)
- [Private paged transactions](spec/models/v3-private-paged-sql.md)
- [Bulk WAL transfer and failure order](spec/models/v3-bulk-commit-transfer.md)
- [Durable page reclamation](spec/models/v3-page-reclamation.md)
- [Adaptive bounded group admission](spec/models/v3-automatic-group-admission.md)
- [Checked catalog census reuse](spec/models/v3-catalog-census-reuse.md) and
  [immutable dense row reachability](spec/models/v3-dense-row-reachability.md)
- [Native platform boundary](spec/models/platform-boundary.md) and
  [Apple target admission](spec/models/apple-only-admission.md)
- [Architecture decision records](adr/README.md)

## Planning and evidence

- [Roadmap and acceptance criteria](roadmap.md)
- [Performance baseline and optimization priorities](doxygen/performance.md)
- [Capacity and performance baseline](spec/capacity-performance-targets.md)
- [V3 and external reference results by layout](development/reference-comparison.md)
- [Compound misses across distinct gaps and durable writes, 96 observations](..//Users/gpicchiarelli/Documents/GlifiStore/engineering/evidence/native-v3-checked-owner-ranges-2026-12-26/results.md) ([method](..//Users/gpicchiarelli/Documents/GlifiStore/engineering/evidence/native-v3-checked-owner-ranges-2026-12-26/README.md))
- [Mixed clients and reopened composite misses, 96 observations](../engineering/evidence/native-v3-generation-checkpoint-2026-12-26/results.md) ([qualification record](../engineering/evidence/native-v3-generation-checkpoint-2026-12-26/README.md))
- [Checked dense index leaves, first compound miss after reopen, terminal grouped JOIN and sparse physical maintenance](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/results.md) ([qualification record](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/README.md))
- [Adaptive group admission, checked compound census, broad projected JOIN and dense reclamation: 887 observations](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/results.md) ([qualification record](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/README.md))
- [Automatic small redo, compound preparation and typed ranges: 759 observations](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/results.md)
- [Deferred home checkpoints, independent exact-hit groups, mixed column placement and pair indexes: 606 observations](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/results.md) ([qualification record](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/README.md))
- [Checked catalog census, counted rank, packed JOIN and incremental reachability: 715 observations](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/results.md)
- [COW intent, exact-hit group commit, incremental columns and JOIN: 930 observations](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/results.md)
- [Durable prefixes, bounded structural mutations and typed execution: 355 observations, 25 profiles](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/results.md)
- [Architectural refinements, sparse DML and bounded execution: 355 observations, 25 profiles plus paired reclamation](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-architectural-refinements-2026-12-22/results.md)
- [Compact redo, typed primary nodes and checked source reuse: 355 observations, 25 profiles](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/results.md)
- [Alternating commit, retained placement, compact slots and JOIN: 355 observations, 25 profiles](https://github.com/gipidevdor/GlifiStore/blob/2444dcb36d17d19d6eddf77a39c21f186ceea48d/engineering/evidence/native-v3-alternating-placement-2026-12-22/results.md)
- [Narrow V3 rows, TEXT execution and durable I/O: 355 observations, 25 profiles](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/results.md)
- [Compact V3 and durable read overlap: 355 observations, 25 profiles (immutable Git archive)](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-compact-overlap-2026-12-21/results.md)
- [Paired system qualification: 355 observations, 25 profiles, concurrent readers and durable commit](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-concurrent-durable-2026-12-20/results.md)
- [Paired operator optimization and primary-key ranking, 166 native observations](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-analytic-operators-2026-12-20/results.md)
- [Comprehensive indicators: 213 observations, 25 profiles and a 17 GiB partitioned dataset](https://github.com/gipidevdor/GlifiStore/blob/93773cc7d82d485f4101a90e3c3742e0a5db51c7/engineering/evidence/native-v3-comprehensive-indicators-2026-12-20/results.md)
- [Contiguous windows, terminal counts and typed staging measurements](../engineering/evidence/native-v3-contiguous-read-2026-12-19/README.md)
- [Dense construction, checkpoint and staged-transfer measurements](../engineering/evidence/native-v3-dense-construction-2026-12-19/README.md)
- [Checked private row streams, grouped counts, point reads and JOIN measurements](../engineering/evidence/native-v3-checked-streams-2026-12-19/README.md)
- [First-read improvements, point reuse and private staging measurements](../engineering/evidence/native-v3-first-read-staging-2026-12-19/README.md)
- [Native compiler readmission, SUM and JOIN reuse, and WAL checks](../engineering/evidence/native-v3-range-sum-reuse-2026-12-18/README.md)
- [SDK 27.3 grouping, paged reads, point updates and WAL checksums](../engineering/evidence/native-v3-gap-reduction-2026-12-15/README.md)
- [Native V3 WAL replay, commit, and reopen](../engineering/evidence/native-v3-wal-apply-2026-12-15/README.md)
- [Native V3 read binding reuse and first-call controls](../engineering/evidence/native-v3-binding-reuse-2026-12-15/README.md)
- [Accepted benchmark retention registry](../engineering/benchmark-retention.json)
- [Bounded V3 commit-cost experiment](development/commit-benchmark.md)
- [Assurance approach and evidence limits](assurance.md)
- [Machine-readable project record](../engineering/project.json)
- [Committed source-tree verification](development/immutable-verification.md)
- [Changelog](../CHANGELOG.md) and [release process](development/releases.md)

## Project policies

- [Governance and maintainership](../GOVERNANCE.md)
- [Contributors](../CONTRIBUTORS.md)
- [Code of conduct](../CODE_OF_CONDUCT.md)
- [Security reporting and review boundaries](../SECURITY.md)
- [BSD 3-Clause license](../LICENSE)
