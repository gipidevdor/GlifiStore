# Independent changed-source structural coverage review

The native coverage build at the final integrated candidate passed all 131 tests after correcting an unused constexpr SQL declaration in a test. It retained 148 raw profiles and 49 separate executable reports. The latest review reproduces all 580 function mapping records and 1,277 zero-direction branch records from the previous review. The independent reviewer compared the final production sources with prior snapshot `a00e9bf1a457d1ee2ce8d5dc2cc8bd76780cc82c`. The nine changed production paths and their exact hashes are recorded in `checked-coverage-changed-lines.json`. The production diff SHA-256 is `4a45ee25f2d15fbc135ff8278892664bd82ebcb45f85f350838bbf137636f7be`. The reviewer rechecked this identity after exporting LLVM details.

`checked-coverage-files.csv` contains 202 whole-file metrics within their respective executable scopes. `checked-coverage-functions.csv` records 580 function mappings intersecting the changed source lines, with individual execution and branch-direction counts. `checked-coverage-uncovered-branches.csv` records 1,277 mapped branch instances for which at least one direction was unexecuted in that executable. The detailed review selected 16 executable scopes, including five whose mappings had no changed-source files. These counts describe the review inventory and may include repeated source mappings across different binaries or specializations. Each scope remains separate.

## Changed-path observations

The following function-level figures count LLVM regions and branch directions overlapping changed lines in the specified executable. Coverage of every condition, path and relational input class remains open.

| Executable scope | Function | Entry count | Changed mapped regions executed/total | Changed mapped branch directions executed/total |
|---|---|---:|---:|---:|
| `glifistore_engine_tests` | `try_projected_join_range` | 113 | 46/53 | 20/26 |
| `glifistore_engine_tests` | `normalized_dense_bigint_range` | 72 | 4/4 | 2/2 |
| `glifistore_engine_tests` | `bounded_dense_bigint_range` | 52 | 6/6 | 4/4 |
| `glifistore_paged_catalog_reader_tests` | `prepare_projected_dense_range` | 17 | 10/10 | 6/8 |
| `glifistore_paged_catalog_reader_tests` | `TableScan::run` | 945 | 23/23 | 12/14 |
| `glifistore_paged_catalog_reader_tests` | `TableScan::accept_row` | 1,637 | 19/19 | 10/10 |
| `glifistore_paged_catalog_reader_tests` | `TableScan::observe_pair_order` | 993 | 9/9 | 6/6 |
| `glifistore_paged_catalog_reader_tests` | `TableScan::accept_fixed_pair` | 1,181 | 4/4 | 2/2 |
| `glifistore_paged_catalog_reader_tests` | `CheckedPrimaryPath::observe` | 2,486 | 14/15 | 7/10 |
| `glifistore_concurrent_writer_fault_tests` | `TransactionState::register_group_candidate` | 272 | 14/15 | 9/12 |
| `glifistore_concurrent_writer_fault_tests` | `TransactionState::release_group_registration` | 1,752 | 9/14 | 5/8 |
| `glifistore_concurrent_writer_fault_tests` | `TransactionState::requests_group_preparation` | 532 | 5/5 | 6/6 |
| `glifistore_paged_storage_tests` | `TableReachabilityCache::find_row_page` | 20 | 22/22 | 16/18 |
| `glifistore_paged_storage_tests` | `TableReachabilityCache::remember_row_page` | 8,196 | 20/23 | 12/18 |
| `glifistore_paged_storage_tests` | `TableReachabilityCache::invalidate` | 214 | 11/11 | 10/10 |
| `glifistore_paged_storage_tests` | `TableGraph::select_record_page` | 9 | 19/21 | 12/16 |
| `glifistore_paged_fault_tests` | `TableGraph::capture_dense_slot` | 40,973 | 18/19 | 12/16 |

## Residual obligations

- Broad projected JOIN owner transfer and typed scans execute through the integrated SQL path. The reader scope reaches the supported preparation and reversed-bound rejection. Repeated preparation and preparation after cursor progress remain uncovered directions in this scope. The SQL scope leaves several admission rejection directions uncovered, including an independently failed projected reader preparation and the non-dense specialization of the selective typed callback. The checked fallback and first-error order remain separate obligations from callback entry and region coverage.
- The catalog reader scope reaches both monotone and inversion outcomes for compound key observation, direct fixed-width acceptance and ordinary result acceptance. Some defensive successor-path identity and slot-count mismatch guards remain unexecuted. Additional adversarial fragments and bounded-key successor tests would improve confidence in the common cursor contract. The proof of index ownership and complete checked census remains required at every native read boundary.
- Automatic group dispatch registration and release execute in the concurrent writer fault scope. That scope leaves registration retry exhaustion and compare-exchange failure directions open, and assertion failure directions have zero counts. The candidate must retain its bounded registration and release invariants across arbitrary schedules. Race-free execution in a finite native campaign cannot establish those invariants for every schedule.
- Dense reachability cache lookup, capture, reuse and invalidation execute in storage and fault scopes. The capacity witness has more than 8,192 capture calls in a storage scope. The four-set eviction branch, replacement of an existing address at full capacity and several rejected capture continuity or replay precondition directions remain unexecuted there. Allocation exceptions, immutable page ownership and stale-generation rejection require their own checked obligations. Reclamation recovery uses the uncached ordinary graph walk.

The two function instantiations with no entries in every selected detailed scope are the `evaluate` visitor's `sql::Select` specialization and the replay lambda inside `inspect_content<verify_reclamation>`. Their zero entry counts agree with the static admission guards. `evaluate` returns through the dedicated SELECT branch before the mutation visitor. `verify_reclamation` calls `inspect_content` without a cache, so it returns through the ordinary walk before constructing the replay callback. All other mapped callables have an observed entry in at least one selected detailed scope. Feasibility analysis of every branch within each function remains open.

The retained files preserve per-executable source mapping, invocation diagnostics and unexecuted direction coordinates for review. Structural coverage, independent verification, exhaustive concurrency schedules, MC/DC and platform durability qualification remain open.
