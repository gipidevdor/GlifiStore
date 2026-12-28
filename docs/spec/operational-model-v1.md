# Operational models and proof obligations v1

This specification defines the modelling discipline for GlifiStore components.
The current baseline is reconstructed from existing C++23 sources. It is not
retroactive evidence that those sources were developed from a verified model.
For subsequent changes, the component model and its review must precede the
implementation. [ADR 0004](../adr/0004-operational-models.md) records this decision.

## Semantic domain

For a component `c`, use the labelled transition system

`M_c = (Q_c, D_c, Σ_c, →_c, Q0_c, Inv_c, Out_c)`.

| Symbol | Meaning |
| --- | --- |
| `Q_c` | Named control states, including relevant transient states |
| `D_c` | Data state: owners, values, generations, offsets, counters and external resources |
| `Σ_c` | Calls, completion events, failures and environmental events in scope |
| `→_c` | Guarded transition relation, including side effects and observable outcome |
| `Q0_c` | Initial control states admitted by construction/open/recovery assumptions |
| `Inv_c` | Predicates required at the declared stable or transient boundaries |
| `Out_c` | Success values, expected errors, exceptional outcomes and process statuses |

Modes `m ∈ Modes_c` are orthogonal configuration, such as memory/file operation,
storage intent, serial/parallel execution, native platform or verification
instrumentation. A mode is not a lifecycle state. A mode change is legal only
through a declared transition; changing an option in documentation does not
reconfigure a live object or alter an existing file.

An explicit initial predicate `Init_c(q,d,m)` restricts the admissible data and
mode configurations with `q ∈ Q0_c`. A listed initial control state alone does
not admit arbitrary heap contents, file bytes, owners or mode values.

Write a transition as `(q,d,m) -- event / outcome --> (q',d',m')`, with an explicit
guard and action. The relation need not be a total deterministic function. I/O,
resource availability, scheduling and concurrent winners can admit several
outcomes. A finite control-state list does not make the complete data state or
the composition of concurrent components finite.

**[I]** denotes an implementation-derived description, subject to its stated
preconditions and source references. It is not a proof. **[P]** denotes a proposed
contract or unimplemented obligation. Test evidence must not promote [P] into [I]
without an implementation and reviewed refinement argument.

## Required contract for each component

Every new component or behavioural change must define, before coding:

1. Owners, borrowed resources, initial states and permitted modes.
2. Stable/transient states and the data predicate that distinguishes each state.
3. Events, guards, successful and failed postconditions, and externally visible effects.
4. Illegal operations: runtime-checked rejection versus caller precondition violation.
5. Safety invariants, publication/visibility points and any synchronization authority.
6. Resource bounds, retry policy, cancellation, destruction and recovery obligations.
7. Liveness assumptions separately from safety; no fairness or time bound is implicit.
8. Requirement IDs, implementation references, tests, evidence and unresolved obligations.

An error postcondition must state the successor state. `err(...)` does not imply
that data, file bytes, cache contents, ownership or health are unchanged. In
particular, distinguish:

- checked recoverable rejection through `Result<T>` / `std::expected`;
- ordinary predicate/absence/admission outcomes explicitly permitted by the API;
- exceptional standard allocation/resource paths not yet fully translated;
- indeterminate persistence outcomes requiring reconciliation;
- caller precondition violations, which are outside the supported relation and
  must not be presented as safely detected errors.

Destructors and move operations are events with lifetime postconditions. A moved
handle, a terminated transaction and a destroyed shared state are distinct facts.
Factory failure means no handle was returned; it does not by itself mean that
no external file was created or modified.

## Implemented component inventory

The detailed models below cover the current source subsystems. Internal helpers
belong to the enclosing component contract; a table row is not a claim that every
source line, allocation failure or memory-model interleaving has been verified.

| Component | Detailed model and implementation authority |
| --- | --- |
| Database state, handles and open modes | [Engine/concurrency](models/engine-concurrency.md); `src/core/database.cpp`, `src/core/state.hpp` |
| Transactions, private writes and commit visibility | [Engine/concurrency](models/engine-concurrency.md); `include/glifistore/database.hpp` |
| Atomic query-fed INSERT | [Statement-local source](models/insert-select-snapshot.md), [ADR 0116](../adr/0116-insert-select-snapshot.md). Owners are `src/core/database.cpp`, `src/core/paged_transaction.cpp` and `src/execution/executor.cpp`. |
| Single-use named query source | [Source ownership](models/single-use-common-table.md), [binding and publication](models/with-integration.md). Owners are `src/parser/parser.cpp` and `src/core/database.cpp`. |
| Root UNION ALL | [Grammar](models/union-all-syntax.md), [admission and output](models/union-all-evaluation.md), [integration](models/union-all-verification.md). Owners are `src/parser/parser.cpp`, `src/core/database.cpp` and `src/execution/executor.cpp`. |
| Table dependency validation and disjoint writer merge | [Concurrent table writers](models/concurrent-table-writers.md); `src/core/database.cpp`, `src/core/state.hpp` |
| Owned SLT runner and optional external test reference | [SQL logic verification](models/sql-logic-tests.md); `tools/sqllogictest/main.cpp`, `tests/sql_logic/` |
| Catalog, tables, delta/base and explicit consolidation | [Engine/concurrency](models/engine-concurrency.md); `src/core/state.hpp` |
| Delta row directory and visible ordinal ownership | [Copy-on-write delta directory](models/delta-row-directory.md); `src/core/delta_rows.hpp` |
| Immutable column definitions shared across catalog generations | [Shared table columns](models/shared-table-columns.md); `src/core/table_columns.hpp` |
| Composite primary-key schema, tuple identity and ordered points | [Composite primary keys](models/composite-primary-key.md); `src/core/composite_primary_key.hpp`, `src/catalog/catalog_validation.cpp`, `src/execution/executor.cpp` |
| V3 persisted two-BIGINT tuple primary index | [Pair primary index](models/v3-bigint-pair-primary-index.md), [ADR 0095](../adr/0095-v3-bigint-pair-primary-index.md) |
| Fixed signed tuple-index path copies and checked absence reuse | [Pair-index refinement](models/v3-pair-index-refinement.md), [ADR 0098](../adr/0098-v3-pair-index-refinement.md) |
| Pair completeness and single-row replacement publication | [Pair publication witness](models/v3-pair-publication-witness.md), [ADR 0101](../adr/0101-v3-pair-publication-witness.md) |
| Bounded checked pair mutation preparation | [Pair preparation](models/v3-bounded-pair-preparation.md), [ADR 0104](../adr/0104-v3-bounded-pair-preparation.md) |
| Adaptive mutation and composite append preparation | [Bulk writes](models/parallel-write-preparation.md), [composite append](models/parallel-composite-append.md); `src/core/database.cpp`, `src/execution/executor.cpp` |
| Result rows and borrowed typed access | [Engine/concurrency](models/engine-concurrency.md); `include/glifistore/types.hpp` |
| Native reference measurement, serial workloads, concurrent clients and process-exit recovery | [Campaign](models/native-reference-campaign.md), [serial workloads](models/native-reference-workloads.md), [concurrent clients](models/native-reference-concurrency.md), [native telemetry](models/native-benchmark-telemetry.md); `benchmarks/reference_workloads.cpp`, `benchmarks/reference_concurrency.cpp`, `benchmarks/reference_large.cpp`, `src/platform/benchmark_process_metrics.hpp`, `engineering/reference_campaign.py` |
| Bounded temporal and exact numeric SQL types | [SQL scalar types](models/sql-scalar-types.md); `src/types/scalars.cpp` |
| Fixed-offset time, intervals and rounded decimal arithmetic | [Fixed-offset and interval model](models/sql-scalar-completion.md); `src/types/scalars.cpp`, `src/parser/parser.cpp`, `src/execution/executor.cpp` |
| Temporal precision, arithmetic and explicit named zone conversion | [Temporal operations](models/temporal-operations.md); `src/execution/temporal_arithmetic.hpp`, `src/platform/named_zone.cpp` |
| Immutable publication and prepared ownership | [Engine/concurrency](models/engine-concurrency.md); `include/glifistore/concurrency/immutable_publication.hpp` |
| SPSC ownership channel | [Engine/concurrency](models/engine-concurrency.md); `include/glifistore/concurrency/spsc_queue.hpp` |
| Bounded parallel executor | [Engine/concurrency](models/engine-concurrency.md); `src/concurrency/parallel_executor.cpp` |
| Engine worker admission | [Parallel engine admission](models/parallel-engine-admission.md); `src/core/database.cpp` |
| Batch defaults and serial controls | [Default parallel admission](models/default-parallel-admission.md); `include/glifistore/database.hpp` |
| Opt-in SELECT materialization | [Parallel SELECT input](models/parallel-select-materialization.md); `src/execution/executor.cpp` |
| Parallel SELECT counts | [Parallel SELECT scans](models/parallel-select-scans.md); `src/execution/executor.cpp` |
| Parallel exact column reductions | [BIGINT SUM](models/parallel-bigint-sum.md), [MIN/MAX](models/sql-min-max.md); `src/execution/executor.cpp` |
| Parallel SELECT projection, predicate marking and grouped counts | [Parallel SELECT output](models/parallel-select-output.md); `src/execution/executor.cpp` |
| Default borrowed SELECT input and aggregate groups | [Borrowed SELECT input](models/borrowed-select-input.md); `src/execution/executor.cpp` |
| Common comparison, reduction and physical strategy contracts | [Execution algebra](models/execution-algebra.md), [key conjunctions](models/key-comparison-conjunction.md); `src/execution/predicate_order.hpp`, `src/execution/executor.cpp`, `src/core/database.cpp` |
| Bound SELECT range predicates | [Bound SELECT ranges](models/bound-select-range.md); `src/execution/executor.cpp` |
| Prepared residual predicate scans | [Residual WHERE dispatch](models/select-residual-predicate.md); `src/execution/executor.cpp` |
| Borrowed direct-column DISTINCT tuples | [Borrowed DISTINCT tuples](models/borrowed-distinct-tuples.md); `src/execution/executor.cpp` |
| Single-table grouping, extrema and duplicate elimination | [HAVING](models/sql-having.md), [MIN/MAX](models/sql-min-max.md), [SELECT quantifier](models/sql-select-quantifier.md); `src/execution/executor.cpp` |
| Bounded range, null-safe and Boolean predicates | [Scalar comparison predicates](models/sql-comparison-predicates.md); `src/parser/parser.cpp`, `src/execution/executor.cpp` |
| Row-value predicate syntax and comparison | [Row operand grammar](models/sql-row-predicate-syntax.md), [row predicates](models/sql-row-predicates.md); `src/parser/parser.cpp`, `src/execution/executor.cpp` |
| Temporal endpoint and duration predicates | [OVERLAPS](models/sql-overlaps.md); `src/parser/parser.cpp`, `src/execution/executor.cpp` |
| Bounded character pattern automaton | [SIMILAR TO](models/sql-similar.md); `src/parser/parser.cpp`, `src/execution/executor.cpp` |
| Conditional expressions, scalar membership and text matching | [CASE](models/sql-case.md), [IN lists](models/sql-in-list.md), [LIKE](models/sql-like.md); `src/parser/parser.cpp`, `src/execution/executor.cpp` |
| Joined and derived SELECT sources and read dependencies | [Joined tables](models/relational-joins.md), [optional disjoint windows](models/join-window-verification.md), [query blocks](models/sql-subqueries.md), [transaction observations](models/concurrent-table-writers.md). Authorities are `src/parser/parser.cpp`, `src/core/database.cpp`, `src/execution/executor.cpp` |
| Named V3 JOIN sources and intermediate rows | [Paged named JOIN execution](models/v3-paged-joins.md). Authorities are `src/core/database.cpp`, `src/execution/executor.cpp` and `src/execution/paged_row_spool.cpp` |
| Native statement lifetime and SELECT inspection | [Reusable syntax](models/explicit-sql-preparation.md), [bound tree](models/native-select-explanation.md), [diagnostics](models/sql-diagnostic-state.md) |
| Reader withdrawal and writer maintenance admission | [Read admission](models/bounded-read-withdrawal.md), [conditional checkpoint](models/v3-conditional-checkpoint.md) |
| Concurrent V3 SELECT and private preparation authority | [Concurrent V3 SELECT](models/v3-concurrent-select.md), [concurrent private preparation](models/v3-concurrent-private-preparation.md). Authorities are `src/core/database.cpp`, `src/core/state.hpp` and `src/catalog/paged_catalog_reader.hpp` |
| Concurrent immutable-root reads during durable transfer | [Durable V3 read overlap](models/v3-durable-read-overlap.md). Authorities are `src/core/database.cpp`, `src/core/state.hpp` and `src/storage/paged/file.cpp` |
| Lateral SELECT scopes and dependent evaluation | [LATERAL derived SELECT](models/sql-lateral.md). Authorities are `src/parser/parser.cpp`, `src/execution/executor.cpp`, `src/execution/packed_bigint_match.hpp` and `src/platform/packed_bigint_match.cpp` |
| Inline ranking over filtered rows and groups | [Ranking windows](models/sql-ranking-windows.md), [paged dense primary ranges](models/v3-paged-ranking-range.md). Implemented in `src/execution/executor.cpp` |
| Quantified arrays, JSON predicates and term search | [Structured predicates](models/structured-predicates.md), [full-text membership](models/sql-fulltext-match.md). Implemented in `src/execution/`, `src/platform/fulltext_word.cpp` |
| Single-relation aliases and qualified column binding | [SELECT relation scope](models/sql-select-relation-scope.md); `src/parser/parser.cpp`, `src/execution/executor.cpp` |
| Immutable BIGINT segment bounds and conservative WHERE pruning | [Column statistics](models/column-statistics-pruning.md); `src/core/state.hpp`, `src/execution/executor.cpp` |
| Borrowed SQL expression operands | [Borrowed operands](models/borrowed-expression-operands.md); `src/execution/executor.cpp` |
| Count-only catalog validation | [Catalog count validation](models/catalog-count-validation.md); `src/catalog/catalog_validation.cpp`, `src/core/database.cpp` |
| Reuse of validated catalog extent | [Catalog size reuse](models/catalog-size-reuse.md); `src/catalog/catalog_validation.cpp`, `src/core/database.cpp` |
| Opt-in catalog-wide consolidation | [Catalog-wide consolidation](models/catalog-wide-consolidation.md); `src/core/database.cpp` |
| Parallel consolidation ranges | [Parallel consolidation ranges](models/parallel-consolidation-ranges.md); `src/core/database.cpp` |
| Dense consolidated BIGINT columns | [Consolidated BIGINT columns](models/consolidated-bigint-columns.md); `src/core/state.hpp`, `src/core/database.cpp`, `src/catalog/catalog_validation.cpp` |
| Native file/VFS and platform modes | [Storage/foundation](models/storage-foundation.md); `src/vfs/native_file.hpp` |
| Native target admission and static platform adapters | [Platform boundary](models/platform-boundary.md); `cmake/Platform.cmake`, `src/platform/` |
| Bounded complete-snapshot cost experiment | [Experiment model](../development/commit-benchmark.md); `benchmarks/commit_cost.cpp` |
| Parallel engine experiment | [Parallel engine benchmark](models/parallel-engine-benchmark.md); `benchmarks/parallel_engine.cpp` |
| Native SQL latency and process peak RSS | [RSS benchmark](models/select-rss-benchmark.md); `benchmarks/select_rss.cpp` |
| Public V3 catalog, WAL and recovery | [SQL file authority](models/v3-public-sql-publication.md); `src/core/database.cpp`, `src/storage/paged/file.cpp` |
| Private V3 writes, cross-table publication and restore | [Private paged SQL](models/v3-private-paged-sql.md), [bounded keyed write set](models/v3-sparse-transaction-write-set.md), [paged mutation](models/v3-paged-mutation-transform.md), [streamed table replacement](models/v3-streamed-table-replacement.md), [dense unary leaf transfer](models/v3-streamed-table-replacement.md#checked-dense-unary-leaf-transfer), [append checkpoint](models/v3-private-append-checkpoint.md) |
| Same-table exact-hit UPDATE rebase | [Row-version validation](models/v3-row-version-validation.md), [ADR 0083](../adr/0083-v3-exact-hit-row-validation.md) |
| Bounded primary predicates and absences | [Predicate validation](models/v3-bounded-predicate-validation.md), [ADR 0099](../adr/0099-v3-bounded-predicate-validation.md) |
| Bounded primary erasure rebase and structural groups | [Erasure model](models/v3-bounded-erasure-rebase.md), [ADR 0102](../adr/0102-v3-bounded-erasure-rebase.md) |
| Logical table and placement revisions | [Logical revision model](models/v3-logical-table-revisions.md), [ADR 0086](../adr/0086-v3-logical-table-revisions.md) |
| Mixed sparse net mutation publication | [Sparse transaction write set](models/v3-sparse-transaction-write-set.md), [ADR 0082](../adr/0082-v3-bounded-sparse-net-publication.md) |
| Exact scalar typed coordinate column segments | [Typed segments](models/v3-typed-coordinate-segments.md), [ADR 0085](../adr/0085-v3-typed-coordinate-column-segments.md) |
| In-memory primary-key lookup and ordinal ownership | [Memory primary-key lookup](models/memory-primary-key-lookup.md) · `src/core/memory_primary_key.cpp`, `src/catalog/catalog_validation.cpp` |
| In-memory SQL point UPDATE binding, work and preparation | [Memory point UPDATE](models/memory-point-update.md) · `src/execution/executor.cpp` |
| In-memory primary-key reads and filtered counts | [Memory point SELECT](models/memory-point-select.md) · `src/execution/executor.cpp` |
| In-memory point staging, extent rebase and publication | [Memory point transactions](models/memory-point-update-transactions.md) · [ADR 0033](../adr/0033-memory-primary-key-update.md) · `src/core/database.cpp` |
| Independent v3 root-only open, checked page reads and append-only WAL | [V3 file foundation](models/v3-file-foundation.md), [deferred empty WAL sync](../adr/0071-v3-defer-empty-wal-sync.md), [alternating durable anchors](models/v3-alternating-durable-anchors.md), [compact resident redo](models/v3-compact-resident-wal.md); `src/storage/paged/` |
| Bounded installed redo prefix and explicit checkpoint | [Retained redo](models/v3-retained-redo-prefix.md), [ADR 0081](../adr/0081-v3-retained-redo-prefix.md) |
| Bounded fresh redo acknowledgement and deferred home checkpoint | [Deferred home checkpoint](models/v3-deferred-home-checkpoint.md), [ADR 0093](../adr/0093-v3-deferred-home-checkpoint.md) |
| Deferred retirement after synchronized home publication | [Installed redo retirement](models/v3-installed-redo-retirement.md), [ADR 0097](../adr/0097-v3-installed-redo-retirement.md) |
| Consuming staging and automatic large fresh-tail publication | [Consuming staged publication](models/v3-consuming-staged-publication.md), [ADR 0100](../adr/0100-v3-consuming-staged-publication.md) |
| Automatic bounded small redo selection | [Small deferred commit](models/v3-automatic-small-deferred-commit.md), [ADR 0103](../adr/0103-v3-automatic-small-deferred-commit.md) |
| Adaptive bounded group admission | [Automatic group admission](models/v3-automatic-group-admission.md), [ADR 0105](../adr/0105-v3-automatic-group-admission.md) |
| Checked dense row-page maintenance | [Dense row reachability](models/v3-dense-row-reachability.md), [ADR 0106](../adr/0106-v3-dense-row-reachability.md) |
| Large fresh-tail publication with separate commit seal | [Tail intent](models/v3-tail-intent.md), [ADR 0084](../adr/0084-v3-tail-intent.md) |
| Fresh-tail publication with a metadata-only COW intent | [COW intent](models/v3-cow-intent.md), [ADR 0087](../adr/0087-v3-cow-intent.md) |
| Bounded dirty column group path copies | [Incremental column groups](models/v3-incremental-column-groups.md), [ADR 0088](../adr/0088-v3-incremental-column-groups.md) |
| Bounded overlapping exact-hit group commit | [Group commit](models/v3-bounded-group-commit.md), [ADR 0089](../adr/0089-v3-bounded-group-commit.md) |
| Proposed multigeneration WAL, grouped acknowledgement and checkpoint | [Multigeneration redo and checkpoint](models/v3-multigeneration-redo.md) [P] |
| Bounded database-wide resident relational row ownership [I] | [Operator row credit and checked spill](models/operator-memory-authority.md) |
| General logical accounting and remaining operator memory domains [P] | [Logical work](models/relational-logical-work.md), [operator memory authority](models/operator-memory-authority.md) |
| V3 clean-page pins and immutable root epochs | [Page cache](models/v3-page-cache.md), [root epochs](models/v3-root-epochs.md) |
| V3 allocation leaves and private allocation and reclamation planning | [Allocation leaves](models/v3-allocation-leaves.md) |
| V3 table descriptors, catalog names, schemas and ordered keys | [Table descriptors](models/v3-table-descriptor.md), [name tree](models/v3-catalog-name-tree.md), [schemas](models/v3-schema-stream.md), [primary index](models/v3_primary_index.md) |
| V3 typed rows and overflow reads | [Row roles](models/v3-row-pages.md), [compact row slots](models/v3-compact-row-page-slots.md), [compact row directory](models/v3-compact-row-directory.md), [typed values](models/v3-row-values.md), [compact BIGINT rows](models/v3-compact-bigint-rows.md), [narrow BIGINT rows](models/v3-narrow-bigint-rows.md), [overflow](models/v3-overflow-leaf.md), [contiguous TEXT overflow](models/v3-contiguous-overflow.md) |
| V3 file admission, native table creation and indexed row reads | [V3 catalog admission](models/v3-live-catalog-preparation.md), [Catalog reader](models/v3-catalog-reader.md), [Catalog identity](models/v3-catalog-identity.md) |
| Durable reserved page credits | [Credit transitions and redo](models/v3-durable-reserved-credits.md) |
| Bounded preparation of large V3 commits | [Private commit staging](models/v3-private-commit-staging.md) |
| Predecessor RootSet reclamation and redo | [RootSet retirement](models/v3-root-set-retirement.md) |
| Checked maintenance reclamation and redo | [Page reclamation](models/v3-page-reclamation.md), [checked physical space release](models/v3-unreachable-space-release.md) |
| Bounded abstract protocol exploration and SQL metamorphic checks | [Finite commit and reclamation model](models/v3-finite-protocol-verification.md), [SQL metamorphic verification](models/sql-metamorphic-verification.md) |
| Private checked row replacement and directory path copying | [Row replacement](models/v3-row-update.md) |
| Private checked keyed insert with directory and index splits | [Directory append](models/v3-row-directory-append.md), [BIGINT index insertion](models/v3-primary-index-insert.md), [catalog publication plan](models/paged-catalog-row-revision.md#one-primary-key-insertion-i) |
| Private checked keyed erasure and lazy locator traversal | [Primary erasure](models/v3-primary-row-erasure.md), [row directory cursor](models/v3-row-cursor.md) |
| Counted directory branches and checked live rank for admitted sparse SQL | [Order-statistic row directory](models/v3-order-statistic-row-directory.md), [ADR 0091](../adr/0091-v3-counted-row-directory.md) |
| Bounded native path reuse and exact monotone index closure during the cold census | [Catalog census reuse](models/v3-catalog-census-reuse.md) |
| Bounded nullable BIGINT compression | [Column blocks](models/bigint-column-block.md); `src/storage/column/` |
| Arena and PMR allocation | [Storage/foundation](models/storage-foundation.md); `src/memory/arena.cpp` |
| Checked arithmetic, LE codec and CRC32C | [Storage/foundation](models/storage-foundation.md); `include/glifistore/core/codec.hpp` |
| Decimal, Date and Timestamp values | [Storage/foundation](models/storage-foundation.md); `src/types/scalars.cpp` |
| Column/selection views | [Storage/foundation](models/storage-foundation.md); `include/glifistore/vector.hpp` |
| Lexer, parser and AST ownership | [Frontend/tooling](models/frontend-tooling.md); `src/lexer/`, `src/parser/`, `include/glifistore/sql/` |
| Reused SQL syntax | [Parser token text](models/parser-token-text.md); `src/core/database.cpp` |
| Binding, SQL coercion and relational execution | [Frontend/tooling](models/frontend-tooling.md); `src/execution/executor.cpp` |
| Sorted durable projection payloads | [Private SQL rows](models/v3-private-sql-rows.md) |
| Durable SELECT result pages, ordering and DISTINCT | [Paged statement results](models/v3-paged-statement-results.md) |
| Durable grouping topology, cardinality and member chains | [Paged grouping](models/v3-paged-grouping.md) |
| Explicit V3 content page reclamation | [Page reclamation](models/v3-page-reclamation.md), [incremental table reachability](models/v3-incremental-reachability.md) |
| Durable paged row deletion and fixed-width updates | [Paged DELETE](models/v3-paged-delete.md), [paged UPDATE](models/v3-paged-update.md) |
| Durable paged column placement | [Paged consolidation](models/v3-paged-consolidation.md), [retained row-backed placement](models/v3-paged-consolidation.md#retained-row-backed-placement) |
| Durable paged catalog accounting, creation and append | [Catalog accounting](models/v3-paged-catalog-accounting.md), [paged CREATE](models/v3-paged-create.md), [paged INSERT](models/v3-paged-insert.md) |
| Ordered primary-key lookup and windows | [Point reads](models/ordered-bigint-point-select.md), [range windows](models/ordered-bigint-range-select.md); `src/execution/executor.cpp`, `src/platform/ordered_sort_work.cpp` |
| Ordered BIGINT key validation | [Catalog keys](models/catalog-ordered-bigint-keys.md); `src/catalog/catalog_validation.cpp` |
| Native typed catalog records and SQL recovery | [V3 catalog recovery](models/v3-sql-catalog-recovery.md); `src/catalog/paged_catalog_reader.cpp`, `src/storage/paged/row_values.cpp` |
| Prototype EBNF compiler and generated recognizer | [Frontend/tooling](models/frontend-tooling.md); `tools/grammar_compiler/` |
| Official grammar provenance/structural auditor | [Frontend/tooling](models/frontend-tooling.md); `tools/sql_grammar_audit/`, `cmake/VerifySqlGrammar.cmake` |
| Reproducible official grammar structural import | [BNF IR](models/official-grammar-ir.md); `tools/sql_grammar_audit/`, `cmake/AuditSqlGrammar.cmake` |
| Assurance metadata and generated status | [Frontend/tooling](models/frontend-tooling.md); `tools/assurance/` |
| C++23 policy checker and compiler probes | [Frontend/tooling](models/frontend-tooling.md); `tools/cpp23_policy/`, `cmake/VerifyCpp23.cmake` |
| CLI process | [CLI transaction session](models/cli-session.md); `cli/main.cpp` |
| Build/check profiles, coverage, fuzz and workflow validation | [Frontend/tooling](models/frontend-tooling.md); [verification profiles](../development/verification.md) |

The `ErrorCode` tag and `Result<T>` representation are the common outcome algebra,
not a separate transaction authority. Changing diagnostic text is different from
changing an error class or its successor-state contract.

## Composition and refinement obligations

The [system algebra](models/system-algebra.md) identifies the admitted value,
ownership and effect boundaries that connect the detailed component models.

For a safety invariant, keep three obligations distinct:

1. Initialization: `Init_c(x) ⇒ Inv_c(x)`.
2. Preservation: `Inv_c(x) ∧ Next_c(x,x') ⇒ Inv_c(x')`, for every admitted transition.
3. Representation: `R_c(s,x) ∧ Inv_c(x) ⇒ ConcreteSafety_c(s)` under the stated environment assumptions.

These formulas are obligations to discharge; listing them proves none of them.
Properties of the abstract model alone do not establish a property of the C++ program.

For a proposed implementation/model relation `R_c`, first require initial-state
correspondence: every admitted implementation initial state relates to an admitted
model initial state, with compatible data and modes. Then review weak simulation:

`R_c(s,x) ∧ ImplStep_c(s,α,o,s') ⇒ ∃x': x ==π_c(α,o)==> x' ∧ R_c(s',x')`.

Here `π_c` is an explicit abstraction of implementation events/outcomes. `==a==>`
allows declared internal `τ` transitions before/after visible event `a`; an
internal implementation event may map to stuttering without a visible model
step. Hiding must not erase commit acknowledgement, poison, returned errors or
other observations in the contract. Alternatively, define `ImplStep_c` directly
at the same abstract API-event granularity and justify that grouping. A safety
simulation alone establishes no progress, fairness or divergence property.

This is a proof obligation, not an assertion that the implication has been proved
for this C++ implementation. Representation, exceptions, OS calls, C++ object
lifetimes and atomic ordering belong in `R_c` and its assumptions. A matching
function name, state enum or successful test is insufficient.

Composition must preserve the following obligations:

| ID | Required property | Boundary and current limitation |
| --- | --- | --- |
| OM-01 | A published catalog is immutable and has a retained owner while read | Publication/transaction lifetime; shared ownership is not a whole-operation lock-free proof |
| OM-02 | In file mode, a returned successful write commit follows the persistence API's successful boundary | Database → snapshot file; memory mode has no file-durability claim, and physical power-loss durability remains unqualified |
| OM-03 | A failed SQL statement preserves the previous transaction-visible candidate | Database evaluation owns a separate candidate; direct private executor helpers do not independently promise transactional rollback |
| OM-04 | Every concurrent access follows the declared owner/order/lifetime protocol | SPSC endpoints, hazards and executor acknowledgements; misuse is not dynamically detected in general |
| OM-05 | A synchronous parallel call returns after its borrowed batch/callback is quiescent | SELECT, consolidation, snapshot preparation and source policy checking share this executor contract. Cancellation is cooperative. |
| OM-06 | Indeterminate persistence is distinct from retryable rejection | File poison → database health; surviving handles and earlier snapshots have separate lifetime states |
| OM-07 | Limits and rejected modes preserve the enclosing operation's semantics | A busy batch falls back before callbacks. Other allowed serial fallbacks are specified for each operator and preserve its logical inputs. |
| OM-08 | Verification profile success requires its requested controls actually execute | Nonempty test selections, supported generator/toolchain, fresh coverage data and bounded fuzz runs |

Environmental assumptions include a compatible compiler/library, supported OS
calls, stated thread confinement, no concurrent handle destruction/move, valid
borrow lifetimes and unmodified externally owned views. The detailed models record
additional assumptions and gaps. Do not claim process-wide determinism while
locale, scheduling, clocks, allocation or external I/O remain uncontrolled.

## Proposed subsystems and modes [P]

These are design obligations, not implemented features. Before implementation,
each row needs an accepted detailed model and ADR where persistence, snapshots,
commit or recovery changes. The abstract lifecycles constrain observable
behaviour; they do not prescribe an unreviewed physical algorithm.

| Planned component | Proposed abstract states / modes | Obligation before implementation |
| --- | --- | --- |
| Final paged HTAP | [V3 root, cache, allocator and recovery](models/final-paged-htap.md) with [bounded SQL execution](final-htap-integration.md) | Implement the [wire contract](storage-v3.md) and pass the [integration gates](../roadmap.md#final-integration-gates) in order |
| Separate binder/planner/cost optimizer | unbound → bound → logical → optimized → physical → validated; rejected terminal outcome | Preserve types, NULL/error semantics and cardinality; define statistics freshness and deterministic tie policy |
| B+Tree indexes | absent → building → validated → available → retiring → reclaimed; failed build discarded | Refine typed SQL order, branch/leaf invariants, split/merge failure and snapshot-safe ranges under the same transaction authority. Hash and ART need a separate decision |
| Per-record MVCC / GC | private → committed → superseded-retained → reclaimable → reclaimed; aborted private version | Define visibility predicate, conflict protocol, minimum-live-snapshot rule and proof that no required version is reclaimed |
| Background consolidation | captured → transforming → validated → commit-attempt → published/discarded/reconciliation | Preserve snapshot visibility, row identity, resource bounds and exactly one visible version across both stores |
| Segment compression | raw → encoded → validated → immutable-published → retired | Define reversible codecs, corruption detection, decoding bounds and transactional ownership |
| SIMD and parallel SQL operators | capability-checked → selected → running → joined → result/error; scalar fallback mode | Never execute unsupported instructions; state scalar-equivalence and floating-point reduction/error-order contracts |
| Adaptive `AUTO` placement | disabled; proposed measuring → deciding → private reorganization → activated/cancelled | Define observation budgets, hysteresis, migration atomicity and unchanged relational semantics; current AUTO is rejected |
| Serializable isolation | configured → executing → validating → committed/aborted | Specify the serialization criterion and anomaly detection; MVCC alone is not the proof |
| Additional platforms/bindings | unsupported → capability-checked → verified-supported | Define ABI/ownership/error mapping, filesystem/thread semantics and native qualification evidence |

## Evidence and methodological status

The transition tables are reviewable specifications. They are not executable
TLA+ models, a model-checker result, an inductive invariant proof or a verified
refinement of the C++ memory model. Requirements and native tests are traced in
[the project record](../../engineering/project.json). The [assurance plan](../assurance.md)
keeps independent verification, tool qualification, structural coverage, DAL and
durability qualification open.

The distinction between state predicates, transition relations and refinement
obligations follows established formal-specification practice; see Leslie Lamport,
[The Temporal Logic of Actions](https://lamport.azurewebsites.net/pubs/lamport-actions.pdf).
The notation here is a project-specific guarded transition specification, not a
claim that a TLA specification has been supplied or checked.
