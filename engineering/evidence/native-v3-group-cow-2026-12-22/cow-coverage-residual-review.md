# Native source coverage and remaining obligations

Final test routing, matching Apple Clang and LLVM 21 tools. The repository's
`coverage.cmake` script passed all 125 registered tests in 96.10 seconds. It
retained 142 profiles (81,209,544 bytes), below its 128 MiB campaign bound, and
49 separate measured executable reports. All listed executables emitted
profiles. Merge, export and report diagnostics were empty. The archived reports
contain the actual inventory, source filter, tool information and per-binary
summaries. The coverage profile used the external SQL reference and comparison
enabled expressly for coverage.

## Selected coverage measurements

The counts below refer to the given executable and the full mapped production
source file. Each fraction is covered/mapped. Shared sources overlap across the
reports; percentages and counts are independent by executable.

| Executable (prefix `glifistore_` omitted) | Source | Lines | Functions | Branch directions |
|---|---|---:|---:|---:|
| `paged_fault_tests` | `file.cpp` | 2039/2587 | 128/141 | 1017/1448 |
| `paged_fault_tests` | `replay.cpp` | 512/620 | 18/18 | 236/318 |
| `paged_fault_tests` | `native_file.hpp` | 193/239 | 21/21 | 57/88 |
| `paged_wire_tests` | `wire.cpp` | 487/545 | 43/46 | 261/340 |
| `concurrent_writer_fault_tests` | `database.cpp` | 751/2261 | 56/109 | 292/1010 |
| `concurrent_writer_fault_tests` | `paged_transaction.cpp` | 1164/1509 | 69/75 | 624/1022 |
| `paged_catalog_writer_tests` | `paged_catalog_writer.cpp` | 3516/5520 | 243/289 | 1558/3036 |
| `paged_catalog_writer_tests` | `paged_catalog_reader.cpp` | 1738/3504 | 159/236 | 829/2110 |
| `paged_catalog_writer_tests` | `column_segment.cpp` | 1236/1576 | 104/112 | 513/814 |
| `engine_tests` | `executor.cpp` | 14829/16660 | 959/1008 | 7109/9297 |
| `engine_tests` | `resident_operator_rows.hpp` | 160/164 | 32/32 | 44/54 |

A focused `llvm-cov export` of eight relevant executables produced the
changed-function CSV and exact branch-direction CSV. The former contains 403
mapped function instantiations with source regions overlapping added or replaced
lines from `git diff --unified=0 HEAD -- src include`, plus the new group commit
test hook header. LLVM code-region counts are used, including broad regions
that span changed lines. The branch CSV includes 1081 observed zero-count
true/false entries for branch sites overlapping those lines, including repeated
template instantiations and defensive assertions. The exact tool invocations
and extraction script are retained. The next table selects relevant functions
and their changed regions and branch directions in their owning executable.
The names and call counts identify the template instantiation where applicable.

| Executable (prefix omitted) | Function | Calls | Changed regions | Changed branch directions |
|---|---|---:|---:|---:|
| `paged_fault_tests` | `inspect_tail_intent` | 136 | 13/13 | 6/6 |
| `paged_fault_tests` | `checked_cow_base` | 38 | 28/30 | 22/28 |
| `paged_fault_tests` | `verify_intent_tail` | 33 | 15/16 | 3/4 |
| `paged_fault_tests` | `recover_cow_intent` | 39 | 68/73 | 44/56 |
| `paged_fault_tests` | `commit_source` (resident) | 181 | 75/76 | 33/46 |
| `paged_fault_tests` | `commit_source` (staged) | 49 | 76/76 | 35/46 |
| `paged_fault_tests` | `install_tail_intent` (resident) | 2 | 11/23 | 2/12 |
| `paged_fault_tests` | `install_tail_intent` (staged) | 37 | 23/23 | 12/12 |
| `paged_fault_tests` | `NativeFile::read` | 3692 | 19/31 | 8/12 |
| `paged_fault_tests` | fault `observe` | 14502 | 7/7 | 6/6 |
| `paged_wire_tests` | `valid_wal_header` | 34 | 10/10 | 8/8 |
| `paged_wire_tests` | `wal_stored_extent` | 3 | 8/8 | 4/4 |
| `concurrent_writer_fault_tests` | `publish` (outer function) | 466 | 13/13 | 10/10 |
| `concurrent_writer_fault_tests` | `may_group_commit` | 490 | 9/9 | 7/10 |
| `concurrent_writer_fault_tests` | `try_publish_group` | 8 | 34/40 | 22/28 |
| `concurrent_writer_fault_tests` | `settle_group` | 8 | 20/21 | 15/18 |
| `concurrent_writer_fault_tests` | `PagedWorkingCatalog::plan_group` | 6 | 133/156 | 72/128 |
| `paged_catalog_writer_tests` | `inspect_incremental_placement` | 4 | 41/49 | 23/36 |
| `paged_catalog_writer_tests` | `stage_incremental_consolidation` | 2 | 43/49 | 27/38 |
| `paged_catalog_writer_tests` | `write_incremental_consolidation` | 2 | 31/40 | 16/30 |
| `paged_catalog_writer_tests` | `ColumnSegmentReader::rewrite_groups` | 2 | 14/23 | 6/18 |
| `paged_catalog_writer_tests` | `ColumnSegmentReader::group_rewrite_page_count` | 2 | 15/17 | 12/14 |
| `paged_catalog_writer_tests` | `rewrite_extent` | 4 | 15/17 | 9/16 |
| `paged_catalog_writer_tests` | `advance_dense_bigints` | 116818 | 11/13 | 6/8 |
| `paged_catalog_writer_tests` | `next_dense_consolidation` (lambda) | 35940 | 4/4 | 2/2 |
| `engine_tests` | `execute_select` | 7227 | 28/28 | 15/18 |
| `engine_tests` | `build_join_stage` (outer function) | 3996 | 39/54 | 14/20 |
| `engine_tests` | `ResidentOperatorArray<size_t>::try_open` | 50 | 9/11 | 4/6 |
| `engine_tests` | `ResidentOperatorArray<int64_t>::try_open` | 24 | 10/11 | 5/6 |

## Remaining verification obligations

- **COW marker admission and recovery.** Header/footer, checksum and exact-anchor
  fixture checks exercised both roll-forward and rollback. In the fault
  executable, the checked base's missing-anchor check, historical-peer identity
  mismatch, allocation-credit rejection and `verify_previous_root_page`
  failure retain unexecuted directions (`file.cpp` 590, 602–606). Recovery's
  defensive missing-authority and extent checks and target RootSet failure and
  credit/ledger rejection (`file.cpp` 1591–1620), encoded-anchor failure (1631)
  and recovery marker binding-sync failure (1638) retain unexecuted reject
  directions. Prioritize a CRC-correct marker bound to a plausible but inexact
  peer or unreadable historical RootSet, and a complete tail with a
  contradictory root authority. Malformed-file validation before these helpers
  protects some of these directions, so a zero count alone does not demonstrate
  a defect or external reachability. Existing live and recovery cut matrices
  include unacknowledged provisional tails and transport read errors; additional
  recovery cuts at binding and final retirement, generation-zero cut matrices,
  mid-pread EOF after checked extent, and late multi-window staged I/O remain
  useful targeted obligations. The resident and staged implementations have
  separate measured instantiations, so the complete staged changed-branch count
  cannot be transferred to the resident instantiation. The native one-million
  row successful witness verifies exact geometry and results outside coverage.
- **Group commit.** `publish` and group-planning success and fallback are
  exercised. `try_publish_group` retains unreached unhealthy-state entry and
  ordinary non-indeterminate publication-error propagation directions
  (`database.cpp` 412, 433); `settle_group` retains some individual fallback
  classifications (460–461). The group planner has extensive unexecuted
  conservative input-authority rejection directions (`paged_transaction.cpp`
  1289–1356), as well as late validation, admission, and plan failures
  (1376–1405). Retain dedicated tests of stale participants, earlier incompatible
  generation/extent changes, mixed request shapes, and pre-arm I/O errors,
  separately checking per-caller outcomes. Some ownership predicates follow
  internal checked construction and require an appropriate lower-level fixture
  to reach. The group model and native timed campaign demonstrate the admitted
  path and the fault tests demonstrate shared indeterminate outcomes; exhaustive queue schedules remain unverified.
- **Incremental column groups.** Actual catalog test fixtures entered group
  rewrite and clean-group preservation. Missing or misaligned group controls,
  unexpected directory/overlay mismatch and scratch-write failures remain
  unreached within the new consolidation helpers (`paged_catalog_writer.cpp`
  1532–1625 and `column_segment.cpp` 1419–1427, 1480–1513). The measured
  `rewrite_groups` entry had no `workers` admission, leaving the optional
  parallel group rewrite's control directions unexercised in this executable.
  Add a packed-group fixture comparing ordinary and worker-backed incremental
  rewrite and bounded failure/cancellation, plus an I/O fault during group
  staging. Fresh-root selection has bound/threshold reject directions absent
  from the catalog writer executable (83–88), although other tests reach COW
  publication; exercise low quota, threshold crossover, live allocation
  credits, and dual-marker options explicitly. The scope of the implemented
  incremental layout remains all eligible dense BIGINT columns.
- **Relational resident arrays and compact projection.** `engine_tests` reached
  compact payload, resident ordinal arrays, typed resident tuples, and scratch
  fallback. The `ResidentOperatorArray` size and credit checks have unexecuted
  directions in individual template instantiations and allocation rejection
  warrants direct credit-release verification. Scratch dense tuple write/read
  failure directions at `executor.cpp` 11243 and 11251 were not reached in the
  focused engine profile; a fault-aware query fixture should verify identical
  output/first-error ordering and credit retirement. Some compact projection
  guards remain directionally uncovered even though the underlying compact
  path and ordinary projection are exercised. `build_join_stage` is a heavily
  instantiated generic implementation; the detailed CSV distinguishes each
  observed and unobserved instantiation. Additional SQL work-limit boundary
  checks should retain the reference comparator order and typed NULL behavior.

These coverage counts are evidence of mapped execution. Requirements-based tests,
finite models, native oracle results and the separately recorded sanitizer profiles
provide their respective evidence. Independent verification, tool qualification,
MC/DC, exhaustive input and schedule exploration, and physical-device durability
qualification remain open.
