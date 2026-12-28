# GlifiStore documentation

Start with the [first SQL and C++ session](https://gipidevdor.github.io/GlifiStore/api/usage_guide.html).
It creates a database, commits two rows and reads them back in a new process.
The [architecture book](https://gipidevdor.github.io/GlifiStore/api/architecture_book.html)
explains how the same data moves through the engine.

## Use GlifiStore

| Task | Guide | Contract |
| --- | --- | --- |
| Build on macOS | [Requirements and commands](development/building.md) | [Target admission](adr/0029-apple-only-product.md) |
| Embed the engine | [C++ example](../examples/quickstart/README.md) | [C++ API](https://gipidevdor.github.io/GlifiStore/api/group__cpp__api.html) · [Errors and ownership](spec/client-semantics-v1.md#ownership-and-failures) |
| Define tables and write queries | [Schema and placement](https://gipidevdor.github.io/GlifiStore/api/database_schema.html) | [SQL subset](spec/client-semantics-v1.md#sql-subset) · [Limits](spec/client-semantics-v1.md#scope-limits) |
| Repeat a query or read batches | [Prepared statements](spec/client-semantics-v1.md#preparation-and-reuse) | [Paged results](spec/models/v3-paged-statement-results.md) |
| Share a database across threads | [Runtime architecture](https://gipidevdor.github.io/GlifiStore/api/runtime_architecture.html) | [Snapshots and commits](spec/client-semantics-v1.md#snapshots-and-commits) |
| Check, copy or restore a file | [Backup and restore](spec/client-semantics-v1.md#operational-verification-backup-and-restore) | [V3 storage](spec/storage-v3.md) · [Recovery](https://gipidevdor.github.io/GlifiStore/api/storage_format.html) |

## Work on the engine

The [implementation overview](architecture.md) describes the current code.
Check the [decision records](adr/README.md) for design choices and the
[roadmap](roadmap.md#final-integration-gates) for work that still needs verification.

- **Build and test** with the [verification profiles](development/verification.md), [C++23 policy](development/cpp23-policy.md) and [code style](development/code-style.md).
- **Review SQL behavior** against the [SQL:2023 baseline](spec/sql-conformance.md), [scalar types](spec/scalars-v1.md) and [SQL logic tests](development/sql-logic-testing.md).
- **Review a change** against the [client contract](spec/client-semantics-v1.md), [concurrency rules](spec/concurrency-v1.md) and [operational models](spec/operational-model-v1.md).
- **Preview the documentation** with the [local build](development/building.md#preview-the-runtime-guide-and-c-api), [publication guide](development/github-publication.md) and [documentation policy](spec/models/documentation-policy.md).

<details>
<summary>Implementation models by subsystem</summary>

- [Concurrent table writers](spec/models/concurrent-table-writers.md) and [transaction dependencies](adr/0013-concurrent-table-writers.md)
- [Checked reads and reusable SELECT bindings](spec/models/v3-paged-table-read.md) and [private paged transactions](spec/models/v3-private-paged-sql.md)
- [V3 storage decision](adr/0048-v3-sql-cutover.md) and [native file recovery](spec/models/v3-file-foundation.md)
- [Bulk WAL transfer and failure order](spec/models/v3-bulk-commit-transfer.md) and [group admission](spec/models/v3-automatic-group-admission.md)
- [Durable page reclamation](spec/models/v3-page-reclamation.md), [catalog census reuse](spec/models/v3-catalog-census-reuse.md) and [dense row reachability](spec/models/v3-dense-row-reachability.md)
- [Native platform boundary](spec/models/platform-boundary.md) and [Apple target admission](spec/models/apple-only-admission.md)

</details>

## Measurements and evidence

[Current limits](spec/client-semantics-v1.md#scope-limits) describe what
the prototype accepts. The [capacity targets](spec/capacity-performance-targets.md)
describe the intended product. Use the [performance guide](https://gipidevdor.github.io/GlifiStore/api/performance.html)
and [native comparison](development/reference-comparison.md) to interpret timings.

The [retention registry](../engineering/benchmark-retention.json) lists the
two campaigns with raw measurements in this checkout, newest first.

| Campaign and method | Results |
| --- | --- |
| [Reusing checks across missing compound keys](../engineering/evidence/native-v3-checked-owner-ranges-2026-12-26/README.md) | [Misses across distinct gaps and durable writes](../engineering/evidence/native-v3-checked-owner-ranges-2026-12-26/results.md) |
| [Checkpoint scheduling and concurrent lookups](../engineering/evidence/native-v3-generation-checkpoint-2026-12-26/README.md) | [Mixed clients and repeated misses after reopen](../engineering/evidence/native-v3-generation-checkpoint-2026-12-26/results.md) |

<details>
<summary>Earlier measurements and archived reports</summary>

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

</details>

See the [verification status](status.md) for known gaps, the
[assurance process](assurance.md) for evidence requirements and the
[project record](../engineering/project.json) for traceability.

[Evidence directory](../engineering/evidence/) ·
[Committed source verification](development/immutable-verification.md) ·
[Commit benchmark](development/commit-benchmark.md)

## Project policies

[Contributing](../CONTRIBUTING.md) · [Support](../SUPPORT.md) ·
[Security](../SECURITY.md) · [Governance](../GOVERNANCE.md) ·
[Code of conduct](../CODE_OF_CONDUCT.md) · [Contributors](../CONTRIBUTORS.md) ·
[Brand](brand.md) · [Release process](development/releases.md) ·
[Changelog](../CHANGELOG.md) · [BSD 3-Clause](../LICENSE)

[Project overview](../README.md) · [Published documentation](https://gipidevdor.github.io/GlifiStore/api/) · [llms.txt](https://gipidevdor.github.io/GlifiStore/llms.txt)
