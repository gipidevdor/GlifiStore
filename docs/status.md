# Assurance status

Generated from `engineering/project.json` by the C++23 assurance tool.
Metadata consistency is not proof of correctness or release acceptance.

GlifiStore is an architectural prototype. Certification: none. DAL: unassigned.

## Requirements

| ID | Requirement | Status |
| --- | --- | --- |
| GFS-FINAL-PAGED-HTAP-001 | Final v3 paged catalog, snapshot ownership and bounded HTAP execution | planned |
| GFS-V3-PRIVATE-SQL-001 | Paged private V3 SQL transactions and streamed table publication | locally_verified |
| GFS-V3-CATALOG-ADMISSION-001 | Checked V3 file admission, native catalog additions and indexed typed reads | locally_verified |
| GFS-V3-ROW-OPS-001 | Atomic unary BIGINT and inline TEXT erasure, singleton append and bounded V3 traversal | locally_verified |
| GFS-V3-ROW-MUTATION-COW-001 | Checked row replacement with directory and name path copying | locally_verified |
| GFS-V3-KEYED-INSERT-PLAN-001 | Checked V3 BIGINT row insertion and catalog path publication | locally_verified |
| GFS-V3-DURABLE-CREDITS-001 | Durable reserved-page credit transitions and incarnation-aware replay | locally_verified |
| GFS-V3-CUTOVER-PREP-001 | Checked V3 typed pages, snapshot ownership and private allocation planning | locally_verified |
| GFS-V3-FILE-FOUNDATION-001 | V3 canonical file envelopes, root-only open and bounded append-only redo | locally_verified |
| GFS-PERF-BIGINT-SELECT-001 | Bound BIGINT leaf filtering for ordinary SELECT | locally_verified |
| GFS-PERF-METAL-COUNT-001 | Exact prepared BIGINT filter and count experiment on Metal | locally_verified |
| GFS-PERF-BRANCHLESS-001 | Measured frontend, filtered count, native byte checks and experimental Metal ordering | locally_verified |
| GFS-MACOS-KERNELS-001 | Measured NEON lexer and contiguous COUNT, with a bounded Metal filter experiment | locally_verified |
| GFS-COLUMN-BLOCK-001 | Canonical bounded nullable BIGINT block compression | locally_verified |
| GFS-COLUMN-STATS-001 | Immutable BIGINT statistics and whole-base predicate pruning | locally_verified |
| GFS-TX-TABLE-001 | Concurrent disjoint-table writers with validated read/write dependencies | locally_verified |
| GFS-SQL-VERIFY-001 | Bounded owned SLT runner, selected public-domain SQL test cases and optional independent reference | locally_verified |
| GFS-REFERENCE-001 | Capacity and measured performance baseline with fivefold stretch targets | planned |
| GFS-REFERENCE-CATALOG-001 | V3 SQL admission of one million rows with thirty BIGINT columns in one file | locally_verified |
| GFS-REFERENCE-WIDE-001 | Bounded 10000-column schemas with checked codec and reopen behavior | locally_verified |
| GFS-REFERENCE-BENCH-001 | Optional paired C++23 reference engine comparison with exact result and configuration checks | locally_verified |
| GFS-MACOS-SYNC-001 | Required macOS full file synchronization request without weaker fallback | locally_verified |
| GFS-FILE-FUZZ-001 | Bounded V3 file and typed catalog rejection and recovery | locally_verified |
| GFS-PLATFORM-001 | Apple-only product with native macOS admission and one Darwin backend | locally_verified |
| GFS-FAULT-001 | Bounded V3 native VFS commit and recovery interruption campaign | locally_verified |
| GFS-BENCH-COMMIT-001 | Bounded native V3 commit-cost experiment | implemented |
| GFS-MODEL-001 | Source-derived component models and prior specification obligations | implemented |
| GFS-VERIFY-001 | Efficient layered native verification with bounded extended campaigns | locally_verified |
| GFS-FOUNDATION-001 | Checked codecs, bounded arena and vector-view primitives | locally_verified |
| GFS-SCALAR-001 | Bounded decimal, Gregorian, clock and interval SQL values | locally_verified |
| GFS-ARCH-001 | Shared prototype catalog and commit authority | locally_verified |
| GFS-SQL-001 | Bounded SQL subset and explicit unsupported syntax | locally_verified |
| GFS-GRAMMAR-001 | Bounded EBNF analysis and generated C++ metadata | locally_verified |
| GFS-CLI-001 | Bounded CLI input and explicit transaction sessions | locally_verified |
| GFS-TX-001 | Prototype snapshots, atomic statements and bounded commit outcomes | locally_verified |
| GFS-STORAGE-001 | V3 page, anchor and WAL ownership for file-backed SQL | locally_verified |
| GFS-HTAP-001 | Manual row-delta/immutable-column snapshot visibility | locally_verified |
| GFS-CPP-POLICY-001 | Mandatory C++23 source rules and scoped deterministic policy checks | locally_verified |
| GFS-CONC-PUB-001 | Bounded immutable publication with native atomic metadata and shared snapshot lifetime | locally_verified |
| GFS-CONC-QUEUE-001 | Bounded single-producer/single-consumer move-only ownership transfer | locally_verified |
| GFS-PARALLEL-001 | Bounded C++23 executor for SELECT, writes and consolidation | locally_verified |
| GFS-MOVE-001 | Const snapshot reads and explicit private-data ownership transfer | locally_verified |
| GFS-PERF-RSS-001 | Borrowed SELECT and payload-free catalog validation with measured peak RSS | locally_verified |
| GFS-OPT-001 | Measured Apple-native optimizer, indexes and SIMD execution | planned |
| GFS-MACOS-001 | Complete functional relational HTAP product on macOS | planned |
| GFS-REPO-001 | Contributor guidance and reproducible installed-package verification | locally_verified |
| GFS-SQLSTANDARD-001 | SQL:2023 Core and explicitly selected optional conformance | planned |
| GFS-DETERMINISM-001 | Reproducible generation/builds and controlled verification replay | planned |
| GFS-ISO-GRAMMAR-001 | Pinned official SQL/Foundation grammar audit and structural import | locally_verified |
| GFS-ASSURE-001 | C++23 traceability metadata validation and scoped evidence | locally_verified |

## Gates

| ID | Gate | Status |
| --- | --- | --- |
| GFS-GATE-REFERENCE-BASELINE | Capacity and declared-workload performance acceptance | open |
| GFS-GATE-FOUNDATION | Verified integrated foundation, including transactional pager integration | open |
| GFS-GATE-SQL-CONFORMANCE | Verified SQL:2023 Core and declared optional feature conformance | open |
| GFS-GATE-MACOS-COMPLETE | Complete functional relational HTAP product on macOS | open |
| GFS-GATE-RELEASE | Release acceptance and qualified claims | open |

## Open hazards

- **GFS-HAZ-001** Acknowledged commit lost or recovered inconsistently: Physical power-loss, disk-full, partial I/O and all crash boundaries remain unqualified. The automatic small deferred route has six bounded child process cuts with exact file bytes and two reopens. Injected space errors leave real filesystem exhaustion open. Killing the child retains the host cache.
- **GFS-HAZ-002** Consolidation duplicates rows or invalidates active snapshots: Large concurrent consolidation and per-record MVCC lifetime campaigns remain open.
- **GFS-HAZ-003** Unbounded work or incorrect SQL result on adversarial input: Differential SQL, fuzz, malformed persistence and allocation fault campaigns remain incomplete.
- **GFS-HAZ-004** Prototype evidence mistaken for certification or complete functionality: Independent verification, tool qualification, structural coverage and full product acceptance remain open.
- **GFS-HAZ-005** Concurrent publication or worker lifetime error corrupts ownership or exposes partial state: Exhaustive weak-memory/reclamation schedules, thread-safety misuse, aggregate retention, allocation faults and a complete platform race-detector campaign remain open. Native metadata progress does not establish whole-operation lock freedom.

## Evidence

- **GFS-EVID-NATIVE-V3-CHECKED-OWNER-RANGES-20261226** passed on macOS 27.3.1 (26C91) arm64, Apple M4, C++23, Apple Clang 21.0.0, local APFS; [record](../engineering/evidence/native-v3-checked-owner-ranges-2026-12-26/README.md).
- **GFS-EVID-NATIVE-V3-GENERATION-CHECKPOINT-20261226** passed on macOS 27.3.1 (26C91) arm64, Apple M4, C++23, Apple Clang 21.0.0, local APFS; [record](../engineering/evidence/native-v3-generation-checkpoint-2026-12-26/README.md).
- **GFS-EVID-NATIVE-V3-DENSE-LEAVES-FOLD-RELEASE-20261226** passed on macOS 27.3.1 (26C91) arm64, Apple M4, C++23, Apple Clang 21.0.0, local APFS; [record](../engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/README.md).
- **GFS-EVID-NATIVE-V3-ADAPTIVE-GROUP-CENSUS-JOIN-20261223** passed on macOS 27.3.1 (26C91) arm64, Apple M4, C++23, Apple Clang 21.0.0, local APFS; [record](../engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/README.md).
- **GFS-EVID-NATIVE-V3-SPARSE-PAIR-TYPED-RANGE-20261223** passed on macOS 27.3.1 (26C91) arm64, Apple M4, C++23, Apple Clang 21.0.0, local APFS; [record](../engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/README.md).
- **GFS-EVID-NATIVE-V3-ERASURE-RANGE-BULK-20261223** passed on macOS 27.3.1 (26C91) arm64, Apple M4, C++23, Apple Clang 21.0.0, local APFS; [record](../engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/README.md).
- **GFS-EVID-NATIVE-V3-BOUNDED-PREDICATE-20261223** passed on macOS 27.3.1 (26C91) arm64, Apple M4, C++23, Apple Clang 21.0.0, local APFS; [record](../engineering/evidence/native-v3-bounded-predicate-2026-12-23/README.md).
- **GFS-EVID-NATIVE-V3-DEFERRED-HOME-20261223** passed on macOS 27.3.1 (26C91) arm64, Apple M4, C++23, Apple Clang 21.0.0, local APFS; [record](../engineering/evidence/native-v3-deferred-home-2026-12-23/README.md).
- **GFS-EVID-NATIVE-V3-CHECKED-RANK-REACHABILITY-20261223** passed on macOS 27.3.1 (26C91) arm64, Apple M4, C++23, Apple Clang 21.0.0, local APFS; [record](../engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/README.md).
- **GFS-EVID-NATIVE-V3-GROUP-COW-20261222** passed on macOS 27.3.1 (26C91) arm64, Apple M4, C++23, Apple Clang 21.0.0, local APFS; [record](../engineering/evidence/native-v3-group-cow-2026-12-22/README.md).
- **GFS-EVID-NATIVE-V3-DURABLE-PREFIX-20261222** passed on macOS 27.3.1 (26C91) arm64, Apple M4, C++23, Apple Clang 21.0.0, local APFS; [record](../engineering/evidence/native-v3-durable-prefix-2026-12-22/README.md).
- **GFS-EVID-NATIVE-V3-ARCHITECTURAL-REFINEMENTS-20261222** passed on macOS 27.3.1 (26C91) arm64, Apple M4, C++23, Apple Clang 21.0.0, local APFS; [record](../engineering/evidence/native-v3-architectural-refinements-2026-12-22/README.md).
- **GFS-EVID-DOCUMENTATION-BOOK-20261222** passed on macOS 27.3.1 (26C91) arm64, Apple Clang 21.0.0, Doxygen 1.18.0, Graphviz 16.1.2; [record](../engineering/evidence/documentation-architecture-book-local-2026-12-22/README.md).
- **GFS-EVID-NATIVE-V3-COMPACT-REDO-REUSE-20261222** passed on macOS 27.3.1 (26C91) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/README.md).
- **GFS-EVID-NATIVE-V3-ALTERNATING-PLACEMENT-20261222** passed on macOS 27.3.1 (26C91) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-alternating-placement-2026-12-22/README.md).
- **GFS-EVID-NATIVE-V3-NARROW-TEXT-DURABILITY-20261222** passed on macOS 27.3 (26C62) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-narrow-text-durability-2026-12-22/README.md).
- **GFS-EVID-NATIVE-V3-COMPACT-OVERLAP-20261221** passed on macOS 27.3 (26C62) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-compact-overlap-2026-12-21/README.md).
- **GFS-EVID-NATIVE-V3-CONCURRENT-DURABLE-20261220** passed on macOS 27.3 (26C62) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-concurrent-durable-2026-12-20/README.md).
- **GFS-EVID-NATIVE-V3-ANALYTIC-20261220** passed on macOS 27.3 (26C62) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-analytic-operators-2026-12-20/README.md).
- **GFS-EVID-NATIVE-V3-COMPREHENSIVE-20261220** passed on macOS 27.3 (26C62) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-comprehensive-indicators-2026-12-20/README.md).
- **GFS-EVID-NATIVE-V3-CONTIGUOUS-READ-20261219** passed on macOS 27.3 (26C62) arm64, Apple M4, C++23, Apple Clang 21.0.0 build 21000503, SDK 27.3, internal APFS; [record](../engineering/evidence/native-v3-contiguous-read-2026-12-19/README.md).
- **GFS-EVID-NATIVE-V3-DENSE-CONSTRUCTION-20261219** passed on macOS 27.3 (26C62) arm64, Apple M4, C++23, Apple Clang 21.0.0 build 21000503, SDK 27.3, internal APFS; [record](../engineering/evidence/native-v3-dense-construction-2026-12-19/README.md).
- **GFS-EVID-NATIVE-V3-CHECKED-STREAMS-20261219** passed on macOS 27.3 (26C62) arm64, Apple M4, C++23, Apple Clang 21.0.0 build 21000503, SDK 27.3, internal APFS; [record](../engineering/evidence/native-v3-checked-streams-2026-12-19/README.md).
- **GFS-EVID-NATIVE-V3-FIRST-READ-STAGING-20261219** passed on macOS 27.3 (26C62) arm64, Apple M4, C++23, Apple Clang 21.0.0 build 21000503, SDK 27.3, internal APFS; [record](../engineering/evidence/native-v3-first-read-staging-2026-12-19/README.md).
- **GFS-EVID-NATIVE-V3-RANGE-SUM-REUSE-20261218** passed on macOS 27.3 (26C62) arm64, Apple M4, C++23, Apple Clang 21.0.0 build 21000503, SDK 27.3, internal APFS; [record](../engineering/evidence/native-v3-range-sum-reuse-2026-12-18/README.md).
- **GFS-EVID-NATIVE-V3-GAP-REDUCTION-20261215** passed on macOS 27.3 (26C62) arm64, Apple M4, C++23, Apple Clang 21.0.0, SDK 27.3, internal APFS; [record](../engineering/evidence/native-v3-gap-reduction-2026-12-15/README.md).
- **GFS-EVID-NATIVE-V3-WAL-APPLY-20261215** passed on macOS 27.3 (26C62) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-wal-apply-2026-12-15/README.md).
- **GFS-EVID-NATIVE-V3-BINDING-REUSE-20261215** passed on macOS 27.3 (26C62) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-binding-reuse-2026-12-15/README.md).
- **GFS-EVID-NATIVE-V3-INLINE-TEXT-20261215** passed on macOS 27.3 (26C62) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-inline-text-2026-12-15/README.md).
- **GFS-EVID-NATIVE-V3-PAGED-READ-REUSE-20261213** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-paged-read-reuse-2026-12-13/README.md).
- **GFS-EVID-NATIVE-V3-PAGED-EFFICIENCY-20261213** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-paged-efficiency-2026-12-13/README.md).
- **GFS-EVID-NATIVE-V3-PAGED-REFERENCE-20261213** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-paged-reference-2026-12-13/README.md).
- **GFS-EVID-NATIVE-V3-PAGED-SORT-CENSUS-20261213** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-paged-sort-census-2026-12-13/README.md).
- **GFS-EVID-NATIVE-V3-PAGED-KEYS-20261213** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-paged-keys-2026-12-13/README.md).
- **GFS-EVID-NATIVE-V3-PAGED-TEXT-20261213** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-paged-text-2026-12-13/README.md).
- **GFS-EVID-NATIVE-V3-PRIVATE-PAGING-20261213** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-private-paging-local-2026-12-13/README.md).
- **GFS-EVID-NATIVE-V3-PAGED-APPENDS-20261212** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-paged-appends-local-2026-12-12/README.md).
- **GFS-EVID-NATIVE-V3-PAGED-PLACEMENTS-20261212** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-paged-placements-local-2026-12-12/README.md).
- **GFS-EVID-NATIVE-V3-PAGED-COVERAGE-20261212** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-paged-coverage-local-2026-12-12/README.md).
- **GFS-EVID-NATIVE-V3-PAGED-STAGING-20261212** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-paged-staging-local-2026-12-12/README.md).
- **GFS-EVID-NATIVE-V3-DURABLE-PAGE-EXECUTION-20261212** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-durable-page-execution-local-2026-12-12/README.md).
- **GFS-EVID-NATIVE-V3-PAGED-READS-20261212** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-paged-reads-local-2026-12-12/README.md).
- **GFS-EVID-NATIVE-V3-CROSS-PATHS-20261212** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-cross-paths-local-2026-12-12/README.md).
- **GFS-EVID-NATIVE-V3-ALGORITHM-REVIEW-20261212** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-algorithm-review-local-2026-12-12/README.md).
- **GFS-EVID-NATIVE-V3-CRITICAL-REVIEW-20261212** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-critical-review-local-2026-12-12/README.md).
- **GFS-EVID-NATIVE-V3-STORAGE-GAPS-20261212** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-v3-storage-gaps-local-2026-12-12/README.md).
- **GFS-EVID-NATIVE-V3-REFERENCE-20261212** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0 Release, internal APFS; [record](../engineering/evidence/native-v3-reference-local-2026-12-12/README.md).
- **GFS-EVID-NATIVE-V3-SQL-CUTOVER-20261211** passed on macOS 27.2.1 (26B131) arm64, Mac16,3, Apple Clang 21.0.0, Homebrew LLVM 23.1.6; [record](../engineering/evidence/native-v3-sql-cutover-local-2026-12-11/README.md).
- **GFS-EVID-NATIVE-V3-SQL-CAPACITY-20261211** passed on macOS 27.2.1 (26B131) arm64, Mac16,3, Apple Clang 21.0.0 Release, internal APFS; [record](../engineering/evidence/native-v3-sql-capacity-local-2026-12-11/README.md).
- **GFS-EVID-NATIVE-V3-ROW-OPS-20261207** passed on macOS 27.2.1 (26B131) arm64, Mac16,3, Apple Clang 21.0.0, Homebrew LLVM 23.1.6; [record](../engineering/evidence/native-v3-row-operations-local-2026-12-07/README.md).
- **GFS-EVID-NATIVE-V3-CATALOG-ADMISSION-20261207** passed on macOS 27.2.1 (26B131) arm64, Mac16,3, Apple Clang 21.0.0, Homebrew LLVM 23.1.6; [record](../engineering/evidence/native-v3-catalog-admission-local-2026-12-07/README.md).
- **GFS-EVID-NATIVE-GUIDELINES-20261207** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple Clang 21.0.0, Homebrew LLVM 23.1.6; [record](../engineering/evidence/native-guidelines-scope-local-2026-12-07/README.md).
- **GFS-EVID-NATIVE-FILE-REFERENCE-20261207** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-file-reference-local-2026-12-07/comparison-tests.log).
- **GFS-EVID-NATIVE-DEFAULT-V2-CAPACITY-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, 16 GiB, Apple Clang 21.0.0, SDK 27.2, C++23 Release; [record](../engineering/evidence/native-default-v2-capacity-local-2026-12-05/admission.json).
- **GFS-EVID-NATIVE-V3-KEYED-INSERT-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-v3-keyed-insert-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-TOOL-QUALITY-20261207** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-tool-quality-local-2026-12-07/README.md).
- **GFS-EVID-NATIVE-QUALITY-REFINEMENTS-20261207** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-quality-refinements-local-2026-12-07/README.md).
- **GFS-EVID-NATIVE-COMPOSITION-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-composition-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-SYSTEM-ALGEBRA-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release, Apple Clang 21.0.0, internal APFS; [record](../engineering/evidence/native-system-algebra-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-ALGEBRA-LAWS-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release, Apple clang 21.0.0, internal APFS; [record](../engineering/evidence/native-algebra-laws-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-ALGEBRA-REFINEMENT-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release, Apple clang 21.0.0, internal APFS; [record](../engineering/evidence/native-algebra-refinement-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-EXECUTION-ALGEBRA-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release, Apple clang 21.0.0, internal APFS; [record](../engineering/evidence/native-execution-algebra-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-TEXT-KEY-GAPS-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release, Apple clang 21.0.0, internal APFS; [record](../engineering/evidence/native-text-key-gaps-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-TEXT-PRIMARY-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release, Apple clang 21.0.0, internal APFS; [record](../engineering/evidence/native-text-primary-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-DARWIN-CODEC-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple clang 21.0.0, LLVM 23.1.6; [record](../engineering/evidence/native-darwin-codec-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-EFFICIENCY-FOLLOWUP-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple clang 21.0.0, LLVM 23.1.6; [record](../engineering/evidence/native-efficiency-followup-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-MATCHED-REFERENCE-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release, Apple clang 21.0.0, internal APFS; [record](../engineering/evidence/native-matched-reference-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-ARCHITECTURE-PASS-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple clang 21.0.0, LLVM 23.1.6; [record](../engineering/evidence/native-architecture-pass-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-DESIGN-REVIEW-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple clang 21.0.0, LLVM 23.1.6; [record](../engineering/evidence/native-design-review-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-QUALITY-CLEANUP-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, Apple clang 21.0.0, LLVM 23.1.6; [record](../engineering/evidence/native-quality-cleanup-local-2026-12-06/README.md).
- **GFS-EVID-LEGACY-CONSOLIDATION-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, AppleClang 21 and LLVM 23.1.6; [record](../engineering/evidence/legacy-consolidation-local-2026-12-06/README.md).
- **GFS-EVID-DOCUMENTATION-GUIDE-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, CMake 4.5.1, Doxygen 1.18.0, Graphviz 16.1.2; [record](../engineering/evidence/documentation-guide-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-CODEBASE-REVIEW-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, AppleClang 21 and LLVM 23.1.6; [record](../engineering/evidence/native-codebase-review-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-CORE-GUIDELINES-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23, AppleClang 21 and LLVM 23.1.6; [record](../engineering/evidence/native-core-guidelines-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-DOMAIN-OWNERSHIP-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release; [record](../engineering/evidence/native-domain-ownership-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-PARALLEL-PATHS-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release; [record](../engineering/evidence/native-parallel-paths-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-ADAPTIVE-PARALLEL-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release; [record](../engineering/evidence/native-adaptive-parallel-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-KEY-PERMUTATION-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release; [record](../engineering/evidence/native-key-permutation-local-2026-12-06/README.md).
- **GFS-EVID-COMPOSITE-PRIMARY-KEY-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release; [record](../engineering/evidence/composite-primary-key-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-REOPEN-RESIDENCY-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release; [record](../engineering/evidence/native-reopen-residency-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-SUM-REOPEN-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release; [record](../engineering/evidence/native-sum-reopen-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-RSS-ALGORITHMS-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release; [record](../engineering/evidence/native-rss-algorithms-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-SCALE-GAPS-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release; [record](../engineering/evidence/native-scale-gaps-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-RSS-FOLLOWUP-20261206** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release; [record](../engineering/evidence/native-rss-followup-local-2026-12-06/README.md).
- **GFS-EVID-NATIVE-RATIONALIZE-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release; [record](../engineering/evidence/native-rationalized-rss-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-RSS-ROUND-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release; [record](../engineering/evidence/native-rss-round-review-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-ENGINE-ITERATION-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release; [record](../engineering/evidence/native-engine-iteration-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-GROUP-CHECKPOINT-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release; [record](../engineering/evidence/native-group-checkpoint-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-PACKED-PRIMARY-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23; [record](../engineering/evidence/native-packed-primary-review-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-PASS-REUSE-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release; [record](../engineering/evidence/native-pass-reuse-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-CONSOLIDATED-RSS-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23 Release; [record](../engineering/evidence/native-consolidated-rss-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-REFERENCE-SCALE-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, 16 GiB, Apple Clang 21.0.0, SDK 27.2, C++23 Release; [record](../engineering/evidence/native-reference-scale-local-2026-12-05/README.md).
- **GFS-EVID-REPOSITORY-ROBUSTNESS-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-repository-robustness-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-LATERAL-ADMISSION-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23; [record](../engineering/evidence/native-lateral-admission-review-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-LATERAL-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23; [record](../engineering/evidence/native-lateral-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-JOIN-FORMS-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23; [record](../engineering/evidence/native-join-forms-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-RELATIONAL-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, C++23; [record](../engineering/evidence/native-relational-queries-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-INPUT-LIFETIME-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-input-lifetime-review-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-CASE-BORROW-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-case-borrow-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-REPLAY-REVIEW-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-replay-review-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-ADMISSION-REVIEW-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-admission-review-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-CONTRACT-REVIEW-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-contract-review-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-CORRECTNESS-ITERATION-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-correctness-iteration-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-CONSTANT-ESCAPE-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-constant-escape-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-SQL-PREDICATES-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-sql-predicates-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-ROBUSTNESS-REVIEW-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-robustness-review-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-INSERT-DISTINCT-BASE-DECODE-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-insert-distinct-base-decode-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-APPEND-RANGES-REOPEN-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-append-ranges-reopen-local-2026-12-05/README.md).
- **GFS-EVID-PRIMARY-KEY-DELETE-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-keyed-delete-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-REFERENCE-COMPARISON-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-reference-comparison-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-QUALITY-REVIEW-20261205** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-quality-review-local-2026-12-05/README.md).
- **GFS-EVID-NATIVE-PAGED-SQL-20261204** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-paged-sql-local-2026-12-04/README.md).
- **GFS-EVID-NATIVE-HOT-PATHS-20261204** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-hot-paths-local-2026-12-04/README.md).
- **GFS-EVID-NATIVE-REFERENCE-COMPARISON-20261202** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-reference-comparison-local-2026-12-02/README.md).
- **GFS-EVID-NATIVE-SQL-SCAN-20261202** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-sql-scan-local-2026-12-02/README.md).
- **GFS-EVID-NATIVE-SQL-VERIFICATION-20261202** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-sql-verification-local-2026-12-02/README.md).
- **GFS-EVID-NATIVE-SQL-CONDITIONAL-SCOPE-20261202** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-sql-conditional-scope-local-2026-12-02/README.md).
- **GFS-EVID-NATIVE-SQL-READ-SURFACE-20261202** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-sql-read-surface-local-2026-12-02/README.md).
- **GFS-EVID-NATIVE-COLUMN-LAYOUT-20261202** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-column-layout-refinement-local-2026-12-02/README.md).
- **GFS-EVID-NATIVE-ALGORITHM-BOUNDS-20261202** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-algorithm-bounds-local-2026-12-02/README.md).
- **GFS-EVID-NATIVE-BOUNDED-DESIGN-20261202** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-bounded-design-local-2026-12-02/README.md).
- **GFS-EVID-NATIVE-OLTP-READS-20261202** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23 Release; [record](../engineering/evidence/native-oltp-reads-local-2026-12-02/README.md).
- **GFS-EVID-NATIVE-REFERENCE-COMPLETE-20261201** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23 Release; [record](../engineering/evidence/native-reference-complete-local-2026-12-01/README.md).
- **GFS-EVID-NATIVE-QUALITY-20261201** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-quality-local-2026-12-01/README.md).
- **GFS-EVID-NATIVE-BLOCK-SUFFIX-20261201** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-block-suffix-local-2026-12-01/README.md).
- **GFS-EVID-NATIVE-FILTERED-REOPEN-20261201** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-filtered-reopen-local-2026-12-01/README.md).
- **GFS-EVID-NATIVE-POINT-PUBLICATION-20261201** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-point-publication-local-2026-12-01/README.md).
- **GFS-EVID-NATIVE-PATH-ITERATION-20261201** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-path-iteration-local-2026-12-01/README.md).
- **GFS-EVID-NATIVE-PATH-OPT-20261201** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-path-optimization-local-2026-12-01/README.md).
- **GFS-EVID-TEMPORAL-OPERATIONS-20261201** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23, native time zone rules 2026f; [record](../engineering/evidence/native-temporal-operations-local-2026-12-01/README.md).
- **GFS-EVID-SQL-SCALAR-COMPLETION-20261201** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-sql-scalar-completion-local-2026-12-01/README.md).
- **GFS-EVID-SQL-SCALAR-TYPES-20261201** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-sql-scalar-types-local-2026-12-01/README.md).
- **GFS-EVID-DELTA-DIRECTORY-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-delta-directory-local-2026-11-30/README.md).
- **GFS-EVID-SNAPSHOT-FOOTPRINT-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-snapshot-footprint-local-2026-11-30/README.md).
- **GFS-EVID-MEMORY-POINT-UPDATE-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/memory-point-update-local-2026-11-30/README.md).
- **GFS-EVID-PAGED-TRANSITION-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, APFS, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/paged-transition-local-2026-11-30/README.md).
- **GFS-EVID-NATIVE-DEAD-CODE-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-dead-code-local-2026-11-30/README.md).
- **GFS-EVID-V3-TRANSITION-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, APFS, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/v3-transition-local-2026-11-30/README.md).
- **GFS-EVID-NATIVE-BIGINT-DELTA-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, APFS, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-bigint-delta-local-2026-11-30/README.md).
- **GFS-EVID-PACKED-DELTA-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, APFS, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-packed-delta-local-2026-11-30/README.md).
- **GFS-EVID-NATIVE-OPTIMIZATION-20261201** passed on macOS 27.2.1 (26B131) arm64, Apple M4, APFS, Apple Clang 21.0.0, C++23; [record](../engineering/evidence/native-optimization-local-2026-12-01/README.md).
- **GFS-EVID-NATIVE-DEFAULT-PARALLEL-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-default-parallel-local-2026-11-30/README.md).
- **GFS-EVID-PARALLEL-SNAPSHOT-CRC32C-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-parallel-snapshot-checksum-local-2026-11-30/asan-ubsan.log).
- **GFS-EVID-PARALLEL-LOOP-REVIEW-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/parallel-loop-review-local-2026-11-30/README.md).
- **GFS-EVID-NATIVE-DARWIN-AUDIT-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, APFS, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-darwin-audit-local-2026-11-30/README.md).
- **GFS-EVID-CRITICAL-REVIEW-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, SDK 27.2, C++23; [record](../engineering/evidence/critical-review-local-2026-11-30/README.md).
- **GFS-EVID-REFERENCE-CURRENT-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, APFS, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-reference-current-local-2026-11-30/README.md).
- **GFS-EVID-REFERENCE-POST-AUDIT-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, APFS, Apple Clang 21.0.0, C++23; [record](../engineering/evidence/native-reference-post-audit-local-2026-11-30/README.md).
- **GFS-EVID-REFERENCE-RECHECK-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, APFS, Apple Clang 21.0.0, C++23; [record](../engineering/evidence/native-reference-recheck-local-2026-11-30/README.md).
- **GFS-EVID-HARDWARE-EXPANSION-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-crc32c-local-2026-11-30/hardware-expansion.md).
- **GFS-EVID-NATIVE-CRC32C-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-crc32c-local-2026-11-30/README.md).
- **GFS-EVID-NATIVE-AUDIT-CYCLE-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-audit-cycle-local-2026-11-30/README.md).
- **GFS-EVID-APPLE-ONLY-20261130** passed on Native macOS arm64; Apple M4; C++23; ASan/UBSan and separate TSan; Apple ictool 27.2 (143); [record](../engineering/evidence/apple-only-local-2026-11-30/README.md).
- **GFS-EVID-REFERENCE-PAIRED-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, APFS, Apple Clang 21.0.0, C++23; [record](../engineering/evidence/native-reference-paired-local-2026-11-30/README.md).
- **GFS-EVID-NATIVE-REVIEW-FOLLOWUP-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-review-followup-local-2026-11-30/README.md).
- **GFS-EVID-NATIVE-REVIEW-ITERATION-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-review-iteration-local-2026-11-30/README.md).
- **GFS-EVID-MACOS-NEON-BRANCHLESS-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/macos-neon-branchless-local-2026-11-30/README.md).
- **GFS-EVID-NATIVE-CODE-QUALITY-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/native-code-quality-local-2026-11-30/README.md).
- **GFS-EVID-V3-FILE-FOUNDATION-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/v3-file-foundation-local-2026-11-30/README.md).
- **GFS-EVID-PAGED-SPARSE-COMMIT-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/multipage-paged-commits-local-2026-11-30/fault-witness.log).
- **GFS-EVID-DURABLE-PAGED-CATALOG-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/durable-paged-catalog-local-2026-11-30/fault-witness.log).
- **GFS-EVID-PAGED-BIGINT-ROWS-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/paged-bigint-rows-local-2026-11-30/focused-tests.log).
- **GFS-EVID-BIGINT-SELECT-PACKED-METAL-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang 21.0.0, SDK 27.2, C++23; [record](../engineering/evidence/bigint-select-packed-metal-local-2026-11-30/README.md).
- **GFS-EVID-METAL-FUSED-COUNT-20261130** passed on macOS 27.2.1 (26B131) arm64; Apple M4; Apple Clang 21.0.0; macOS SDK 27.2; C++23; [record](../engineering/evidence/metal-fused-count-local-2026-11-30/README.md).
- **GFS-EVID-MACOS-BRANCHLESS-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple M4; Apple Clang 21.0.0; macOS SDK 27.2; C++23; [record](../engineering/evidence/macos-branchless-local-2026-11-29/README.md).
- **GFS-EVID-MACOS-KERNELS-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple M4; Apple Clang 21.0.0; macOS SDK 27.2; C++23; [record](../engineering/evidence/macos-kernels-local-2026-11-29/README.md).
- **GFS-EVID-POINT-REOPEN-BUFFER-CODEC-20261130** passed on macOS 27.2.1 (26B131) arm64, Apple M4, APFS, Apple Clang 21.0.0, C++23; [record](../engineering/evidence/native-point-reopen-cache-codec-2026-11-30/README.md).
- **GFS-EVID-PAGED-COMPONENTS-20261129** passed on macOS 27.2.1 (26B131) arm64, Apple M4, APFS, Apple Clang 21.0.0, C++23; [record](../engineering/evidence/paged-components-local-2026-11-29/storage-witnesses.log).
- **GFS-EVID-NATIVE-FORMAT-20261129** passed on macOS 27.2.1 arm64; Apple Clang 21.0.0; C++23; CMake 4.5.0; Ninja; clang-format 21.1.8; [record](../engineering/evidence/native-formatting-local-2026-11-29/README.md).
- **GFS-EVID-INDEX-GRAMMAR-COLUMNS-20261129** passed on macOS 27.2.1 (26B131) arm64, Apple M4, APFS, Apple Clang 21.0.0, C++23; [record](../engineering/evidence/roadmap-index-grammar-columns-2026-11-29/README.md).
- **GFS-EVID-ROW-BLOCKS-20261129** passed on macOS 27.2.1 (26B131) arm64, Apple M4, APFS, Apple Clang 21.0.0, C++23, reference engine 3.54.1; [record](../engineering/evidence/row-blocks-local-2026-11-29/README.md).
- **GFS-EVID-NATIVE-INTERLEAVINGS-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple M4; Apple Clang 21.0.0; C++23; [record](../engineering/evidence/native-publication-integration-2026-11-29/README.md).
- **GFS-EVID-APPEND-SYNC-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple M4; APFS; Apple Clang 21.0.0; C++23; reference engine 3.54.1; [record](../engineering/evidence/append-sync-local-2026-11-29/fault-summary.log).
- **GFS-EVID-FIXED-POINT-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple M4; APFS; Apple Clang 21.0.0; C++23; reference engine 3.54.1; [record](../engineering/evidence/fixed-width-point-local-2026-11-29/fault-summary.log).
- **GFS-EVID-SNAPSHOT-PREP-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple M4; Apple Clang 21.0.0; C++23; matched native Release and separate ASan/UBSan and TSan; [record](../engineering/evidence/snapshot-preparation-local-2026-11-29/fault-summary.log).
- **GFS-EVID-REFERENCE-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple M4; 16 GiB; APFS SSD; Apple Clang 21/SDK 27.2; C++23; CMake 4.5.0; Ninja; reference engine 3.54.0; [record](../engineering/evidence/reference-baseline-local-2026-11-29/README.md).
- **GFS-EVID-CURRENT-WAL-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple Clang 21.0.0; C++23; native Debug ASan/UBSan; [record](../engineering/evidence/current-wal-only-local-2026-11-29/fault-summary.log).
- **GFS-EVID-PAGE-WAL-INTEGRATION-20261129** passed on macOS 27.2.1 arm64; Apple Clang 21.0.0; C++23; native Debug ASan/UBSan and separate TSan; [record](../engineering/evidence/page-wal-integration-2026-11-29/asan-tests.log).
- **GFS-EVID-PAGE-WAL-V2-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple M4; APFS SSD; Apple Clang 21/SDK 27.2; LLVM 23 analyzer/fuzzer; C++23; CMake 4.5.0; Ninja 1.13.2; [record](../engineering/evidence/page-wal-v2-local-2026-11-29/SOURCE_IDENTITY.txt).
- **GFS-EVID-EXPRESSION-CATALOG-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple M4; Apple Clang 21.0.0; C++23; matched native Release and separate sanitizer configurations; [record](../engineering/evidence/expression-catalog-local-2026-11-29/README.md).
- **GFS-EVID-LOW-RSS-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple M4; Apple Clang 21.0.0; C++23; CMake 4.5.0; matched Release and separate sanitizer configurations; [record](../engineering/evidence/low-rss-native-2026-11-29/README.md).
- **GFS-EVID-PARALLEL-ENGINE-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple M4; Apple Clang 21.0.0; C++23; CMake 4.5.0; ASan/UBSan, TSan and native Release; [record](../engineering/evidence/parallel-engine-local-2026-11-29/README.md).
- **GFS-EVID-MACOS-PLATFORM-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple M4; Apple Clang 21.0.0; SDK27.2; C++23; CMake 4.5.0; Ninja 1.13.2; LLVM23 analyzer; [record](../engineering/evidence/macos-platform-local-2026-11-29/README.md).
- **GFS-EVID-SNAPSHOT-FAULT-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple M4; 16 GiB; APFS SSD; Apple Clang 21.0.0; LLVM23 for fuzz/analyzer; C++23; CMake 4.5.0; Ninja 1.13.2; [record](../engineering/evidence/snapshot-fault-local-2026-11-29/asan-tests.log).
- **GFS-EVID-ROADMAP-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple Clang 21.0.0; C++23; CMake 4.5.0; Ninja 1.13.2; Debug with ASan/UBSan and separate TSan; [record](../engineering/evidence/roadmap-increment-2026-11-29/README.md).
- **GFS-EVID-VERIFY-MODELS-20261129** passed on macOS 27.2.1 arm64; native Apple clang 21.0.0; LLVM23 clang-tidy and complete fuzz compiler/runtime; C++23; CMake4.5.0; Ninja; [record](../engineering/evidence/verification-models-local-2026-11-29/README.md).
- **GFS-EVID-CPP23-CONCURRENCY-20261129** passed on macOS 27.2.1 arm64; Apple clang 21.0.0; C++23; CMake 4.5.0; Ninja Debug; separate ASan/UBSan and TSan; [record](../engineering/evidence/cpp23-concurrency-local-2026-11-29/README.md).
- **GFS-EVID-REPO-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple clang 21.0.0; C++23; CMake 4.5.0; Unix Makefiles; sanitizer Debug and Release; [record](../engineering/evidence/repository-foundation-2026-11-29/README.md).
- **GFS-EVID-MACOS-FIRST-20261129** failed on macOS 27.2.1 (26B131) arm64; Apple clang 21.0.0; C++23; CMake 4.5.0; Ninja Debug; ASan+UBSan; [record](../engineering/evidence/macos-local-2026-11-29/tests-first.log).
- **GFS-EVID-MACOS-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple clang 21.0.0; C++23; CMake 4.5.0; Ninja Debug; ASan+UBSan; [record](../engineering/evidence/macos-local-2026-11-29/README.md).
- **GFS-EVID-ISO-GRAMMAR-20261129** passed on macOS 27.2.1 arm64; Apple clang 21.0.0; C++23; CMake 4.5.0; Ninja Debug; ASan+UBSan; [record](../engineering/evidence/sql-grammar-local-2026-11-29/README.md).
- **GFS-EVID-CONCURRENT-SQL-20261129** passed on macOS arm64; Apple clang21; C++23; CMake4.5.0; ASan+UBSan and separate TSan; reference engine 3.54.1 reference; [record](../engineering/evidence/concurrent-sql-local-2026-11-29/README.md).
