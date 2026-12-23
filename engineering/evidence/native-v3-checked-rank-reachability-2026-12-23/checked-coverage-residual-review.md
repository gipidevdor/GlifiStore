# Native source coverage and remaining obligations

The initial measured-source coverage run passed all 126 tests in 95.44 s.
A minimal rank writer member-extraction correction was then integrated. The
final official native source coverage campaign passed 126/126 tests in 92.37 s,
using Apple Clang and its matching Xcode LLVM tools. It retained 143 raw
profiles totaling 83,870,400 bytes within the 128 MiB campaign bound. The
coverage script accepted 49 separately measured executable reports, with no
merge, export or report diagnostics. The archive retains the exact final
per-executable summaries, tool identity, test inventory and diagnostics. The
coverage comparison and reference profiles were enabled for this run.

## Selected coverage measurements

Each fraction below is covered/mapped in the named executable. Shared sources
overlap across executable scopes; counts cannot be added to produce a global
coverage value.

| Executable (prefix `glifistore_` omitted) | Source | Lines | Functions | Branch directions |
| --- | --- | ---: | ---: | ---: |
| `concurrent_writer_fault_tests` | `paged_catalog_reader.cpp` | 1651/3707 | 162/254 | 737/2234 |
| `concurrent_writer_fault_tests` | `primary_index.cpp` | 395/928 | 33/51 | 215/637 |
| `paged_catalog_reader_tests` | `paged_catalog_reader.cpp` | 2883/3707 | 230/254 | 1417/2234 |
| `paged_rows_tests` | `rows.cpp` | 468/516 | 31/31 | 251/323 |
| `paged_rows_tests` | `rows.hpp` | 105/129 | 16/17 | 81/124 |
| `paged_catalog_writer_tests` | `paged_catalog_writer.cpp` | 3643/5571 | 251/293 | 1628/3048 |
| `paged_catalog_writer_tests` | `paged_transaction.cpp` | 1023/1596 | 66/79 | 500/1076 |
| `paged_catalog_writer_tests` | `row_append.cpp` | 73/259 | 4/10 | 30/144 |
| `engine_tests` | `executor.cpp` | 14939/16783 | 967/1014 | 7194/9395 |
| `engine_tests` | `resident_operator_rows.hpp` | 212/218 | 39/39 | 57/70 |
| `paged_fault_tests` | `file.cpp` | 2095/2634 | 133/143 | 1037/1462 |
| `paged_fault_tests` | `reachability.cpp` | 227/338 | 19/22 | 109/182 |

The focused extraction runs matching `llvm-cov export` on ten relevant
executables with a positive source filter. It maps code regions and branch
sites in added or replaced owned source lines relative to the exact prior Git
checkpoint. The final CSV contains 628 mapped function/source instantiations.
The branch CSV contains 972 observed branch-site/instantiation entries with
at least one zero-count direction, including repeated template instances and
assertion rejection directions. The original source ranges, exact invocations
and extraction script remain available. The next table selects changed-region
and branch-direction counts from their corresponding owning executables.

| Executable (prefix omitted) | Function | Calls | Changed regions | Changed branch directions |
| --- | --- | ---: | ---: | ---: |
| `paged_catalog_reader_tests` | `TableScan::verify_key` | 558 | 12/12 | 8/8 |
| `paged_catalog_reader_tests` | `CheckedPrimaryPath::consecutive` | 477 | 15/17 | 10/18 |
| `paged_catalog_reader_tests` | `CheckedPrimaryPath::complete_pages` | 12 | 8/8 | 5/6 |
| `concurrent_writer_fault_tests` | `CheckedPrimaryPath::read_node` | 28795 | 23/26 | 13/18 |
| `concurrent_writer_fault_tests` | `CheckedPrimaryPath::observe` | 14875 | 11/11 | 9/10 |
| `concurrent_writer_fault_tests` | `TableScan::accept_fixed_row` | 15628 | 8/8 | 5/6 |
| `concurrent_writer_fault_tests` | `CatalogScan::charge_reads` | 54333 | 4/4 | 2/2 |
| `paged_rows_tests` | `RowDirectoryView::open_body` | 172 | 26/26 | 16/16 |
| `paged_rows_tests` | `encode_row_directory_branch` | 153 | 28/30 | 15/20 |
| `paged_rows_tests` | `lookup_row_directory` (rank fixture) | 8 | 57/61 | 29/44 |
| `paged_catalog_writer_tests` | `try_stage_sparse_write` (outer function) | 25 | 13/13 | 7/8 |
| `paged_catalog_writer_tests` | `successor_extent` | 23 | 16/19 | 9/14 |
| `paged_catalog_writer_tests` | `row_directory_child_total` | 25 | 7/8 | 4/6 |
| `engine_tests` | `ResidentBigintRows::grow` | 1965 | 12/12 | 6/6 |
| `engine_tests` | `ResidentBigintRows::try_append` (span dense input) | 113758 | 12/18 | 6/8 |
| `engine_tests` | `ResidentBigintRows::try_append` (checked inline dense input) | 79546 | 12/18 | 6/8 |
| `engine_tests` | `PagedJoinRows::append_dense` (span input) | 477293 | 14/19 | 7/10 |
| `engine_tests` | `PagedJoinRows::promote` | 188 | 8/8 | 6/6 |
| `engine_tests` | `PagedJoinRows::copy_bigints` | 28140 | 14/20 | 8/12 |
| `paged_fault_tests` | `TableReachabilityCache::find` (outer function) | 18 | 4/4 | 2/2 |
| `paged_fault_tests` | `TableReachabilityCache::remember` | 7 | 4/4 | 2/2 |
| `paged_fault_tests` | `TableReachabilityCache::invalidate` | 261 | 6/6 | 6/6 |
| `paged_fault_tests` | `TableGraph::walk_rows` | 96 | 15/17 | 7/12 |
| `paged_fault_tests` | `inspect_content` (reclaim replay lambda) | 1 | 10/12 | 7/12 |

## Remaining verification obligations

- **Exact catalog census and fixed-width accounting.** The cold fault-engine
  fixture proves actual sorted (4 requested index reads), reverse (8) and
  ordinary (4,100) traversals of a four-node tree with 2,048 rows. It verifies
  the budget limit, newly reached leaf I/O failure and exact cold SQL commit.
  The reader fixtures cover first, intermediate and final extra index entries,
  two branch levels, all three record carriers, an earlier key mismatch with a
  later malformed record and balanced false directory child counts. Coverage
  still records zero directions in the optional node-frame allocation fallback
  and a budget failure at a cached-node hit (`paged_catalog_reader.cpp` 548,
  556–561). A lower cap ending on the cached-node request and an allocation
  fault in optional frame acquisition warrant direct tests. Consecutive-path
  geometry checks at 528–541 include defensive depth, same-node count and
  exact-slot invariants. A branch that skips an interior sibling of the same
  parent and a prior descendant with an unvisited trailing slot would add
  precision to the reached malformed closure fixtures. Some equal-path or
  differing-height outcomes are excluded earlier by exact key/RowId and
  checked height admission; a zero mapped count does not establish a defect.
  Corrupted reached dense segment tiles specifically within the native
  accounting path and method-level wide/keyless limit cases remain additional
  direct verification obligations. Persisted untrusted extent authentication
  and a direct cold-closure fuzz seed are still separate work.
- **Counted row directories and exact rank.** The counted codec and rank
  fixture exercise mode 2, count overflow/shape checks, checked lookup, correct
  live rank across tombstones and a reused output owner; a balanced false
  sibling count in the catalog reader must reject even if the total agrees.
  The changed rank lookup's internal bound-corruption directions at
  `rows.hpp` 239, 264–265, 276 and 289–290 retain zero counts in specific
  instantiations. Extend direct rank cases to incompatible high-water,
  selected-child count mismatch, zero-live interior subtree and deeper trees,
  with exact failure and no stale output. The sparse planner's rank guard
  and memo reuse directions at `paged_transaction.cpp` 746–758 require a
  direct multi-statement repeated-key/overlay test and reached read failure
  that preserves ordinary fallback. Writer successor proofs at 1035–1042
  still have partially reached directions, so add exact identity-creation,
  noncounted path-copy and mixed-generation fallback controls. `row_append.cpp`
  remains particularly lightly covered in the selected writer executable;
  branch split across the counted fanout, zero-live children, legacy branch
  extension, erasure and retry at partial physical boundaries deserve
  explicit cases. The supplemental counted-directory fuzz harness is scoped
  separately from these requirements-based tests.
- **Packed resident JOIN rows.** The engine tests reach dense typed append,
  bounded resident growth, individual value lookup, scratch promotion and
  ordinary execution with shared statement credits. `ResidentBigintRows`
  retains unexecuted direct width-limit admission at line 347 and assert
  failure directions at 337/346. The admitted SQL schema and bounded operator
  widths protect some of these internal preconditions. Additional tests should
  directly force resident credit denial at growth, optional allocation
  failure after reserving replacement bytes and repeated ownership moves,
  checking that credit and prior rows survive partial promotion failure.
  `PagedJoinRows::append_dense` and `copy_bigints` retain some unexecuted
  fallback and scratch transfer failure directions across their template
  instantiations. Add a fault-aware query fixture reaching first scratch
  write/read failure, preserving the original row emission order, exact
  comparison work and credit retirement. Nullable, overflow, arbitrary typed
  schemas and unsupported join forms retain ordinary paths.
- **Incremental reclamation witness.** The native fault and storage tests
  reach capture, exact descriptor replay, invalidation of intersecting reused
  addresses and unchanged ordinary recovery. The optional capture's allocation
  and capacity decline directions (`reachability.cpp` 328–355) are not all
  reached; additionally test the maximum retained read count, fallback under
  scratch contention and the independent reached graph failure precedence.
  The cached replay's logical-read cap and current-root/reserve intersection
  decline directions at `file.cpp` 439–445 remain unexercised in the measured
  fault replay instance; verify a conservatively declined exact-descriptor
  witness delegates to the ordinary check on changed geometry. The replay
  caller's visit-error direction 449 remains zero; the production scratch
  callback defers its mark failure, so an explicit fault fixture must show
  it cannot mask a later graph failure. Ownership comparator directions for
  different file identity, future generation and high-water bound at
  `reachability.cpp` 379–380 remain residual; native cache instances bind
  one file and adoption invalidates reused addresses. Multi-table capacity
  eviction, generation transitions across old pins, and power interruption
  during retirement of reused credits require additional targeted witnesses.
  General durable retirement ledger and physical-media qualification remain
  open.

These coverage data show mapped executions, alongside the exact native
oracles, finite protocol exploration and sanitizer profiles. Statement/branch completeness, MC/DC, independent verification, tool
qualification, exhaustive schedule exploration and device power-loss
qualification remain open.
