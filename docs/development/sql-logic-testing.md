# SQL logic and concurrent writer verification

GlifiStore uses an owned C++23 SQL logic test runner and selected public-domain
SQL cases. The original Tcl harness and external proprietary test harnesses are
not imported. Source selection, transformations and licenses are recorded under
`tests/sql_logic/`; raw upstream sources are test fixtures, not build tools or
runtime dependencies.

The runner and [concurrent writer tests](../../tests/concurrent_writer_tests.cpp)
exercise separate properties. SQL result comparisons do not verify transaction
scheduling or persistence. The [concurrent writer model](../spec/models/concurrent-table-writers.md)
and [SQL logic model](../spec/models/sql-logic-tests.md) were reviewed before code.

## Build and run

The normal test build enables the owned runner. The optional external reference
has automatic discovery, required and disabled modes. Consult the SQL logic CMake
configuration for the option and dependency selection; configuration reports
whether the reference is enabled. The installed engine has no reference-library
dependency in any mode.

The reference library must expose the hard-heap-limit API used by the bounded
adapter. CMake checks compilation and linking rather than trusting the version
number alone. Some macOS SDKs hide this API, so select a full development package
through CMake's dependency search paths. Clear stale SDK include/library cache
entries when switching installations. Automatic discovery disables an unavailable
reference with a clear message; required mode fails configuration.

```sh
cmake --preset sanitizers
cmake --build --preset sanitizers
ctest --test-dir build -L sql_logic --output-on-failure --no-tests=error
ctest --test-dir build -R '^concurrent_writer$' --output-on-failure --no-tests=error
```

The `quick` profile includes the bounded SQL logic tests. Concurrent writer tests
also carry the `concurrency` label for the separate ThreadSanitizer profile.
Corpus provenance checks validate pinned source and transformed-script hashes;
missing or modified fixtures fail rather than silently reduce the campaign.

## SQL result contract

The supported SLT subset includes `statement ok`, `statement error` and `query`
records with integer/real/text columns and explicit sorting. Parse and validate
the whole bounded script before executing any record. Invalid/unknown directives,
unsupported SQL, setup errors and incorrect results are failures; they do not
automatically become skipped tests. Explicit engine conditions are counted, and
an empty or entirely skipped campaign fails.
The profile requires `----` even for an empty query result. The reference engine
runs with bounded VM work, SQL/result sizes, a 64 MiB page/heap budget and in-memory
temporary storage. Explicit TEMP schemas, PRAGMA and attached databases are
outside the supported reference profile; policy/resource failures cannot count
as a successful expected SQL error. The reference engine heap budget is local to this
single-reference test process and is not a whole-process GlifiStore memory bound.

Check column count and expected result cardinality. `rowsort` compares sorted
whole rows and retains duplicates. `nosort` checks the given sequence; use a
total SQL `ORDER BY` when that sequence is a semantic requirement. Explicit
`valuesort` compares flattened cells and intentionally relaxes associations.

## Implemented SQL verification matrix

The [client semantics](../spec/client-semantics-v1.md#sql-subset) define the
admitted operations. Each passing common script checks independent expected
values on GlifiStore and, when enabled, on the external SQL reference. The
native scripts and C++ tests cover product contracts and failure diagnostics.

| Implemented surface | Native and property coverage | SQL logic coverage |
| --- | --- | --- |
| Tokens, identifiers and expression grammar | AST structure, precedence, parameter positions and token/node/depth limits in [frontend tests](../../tests/sql_tests.cpp). Generated inputs in [properties](../../tests/property_tests.cpp) and [frontend fuzzing](../../fuzzing/sql_frontend.cpp). | Quoted input, contextual CASE operands and parenthesized predicates in [mutation predicates](../../tests/sql_logic/common/mutation-predicates.slt). |
| CREATE TABLE, INSERT, UPDATE and DELETE | Constraints, binding, rejected write state, snapshot visibility and reopen in [engine tests](../../tests/engine_tests.cpp). A row model checks mutations across storage modes in [properties](../../tests/property_tests.cpp). | Constraint rollback, simultaneous assignments and NULL-aware deletion in [common cases](../../tests/sql_logic/common/glifistore-common.slt) and [mutation predicates](../../tests/sql_logic/common/mutation-predicates.slt). Intent and strict type admission in [native contracts](../../tests/sql_logic/glifistore/contracts.slt). |
| Arithmetic, comparison, CASE, IN, LIKE and NULL | Typed result and first-error checks in [engine tests](../../tests/engine_tests.cpp). Checked arithmetic and a separate LIKE oracle in [properties](../../tests/property_tests.cpp). | Mixed arithmetic and truth tables in [common cases](../../tests/sql_logic/common/glifistore-common.slt), [select expressions](../../tests/sql_logic/common/select-expressions.slt) and [conditional relations](../../tests/sql_logic/common/conditional-relations.slt). |
| Single-relation scope, grouping, HAVING, DISTINCT, ordering and paging | Bound names, aggregates, work limits, layout transitions and result windows in [engine tests](../../tests/engine_tests.cpp). Aggregates and ordered pages compared with a row model in [properties](../../tests/property_tests.cpp). | Qualified projections, distinct rows and grouped counts and extrema in [conditional relations](../../tests/sql_logic/common/conditional-relations.slt) and [select expressions](../../tests/sql_logic/common/select-expressions.slt). OFFSET and FETCH, including evaluation order, in [exact scalars and windows](../../tests/sql_logic/glifistore/exact-scalars-windows.slt). |
| Joined and derived sources | Independent enumeration of nullable join bags in [properties](../../tests/property_tests.cpp). Snapshot observation and typed results in [relational integration](../../tests/relational_integration_tests.cpp). | Join modes, merged keys, nested operands, comma precedence and derived operands in [common joins](../../tests/sql_logic/common/relational-joins.slt). Missing, duplicate and ambiguous names and invalid operands in [rejected joins](../../tests/sql_logic/glifistore/relational-join-errors.slt). |
| Lateral SELECT sources | Frontend operand and parameter checks in [SQL tests](../../tests/sql_tests.cpp). Correlated scope, LEFT extension, read observation, lookup and mask equivalence in [relational integration](../../tests/relational_integration_tests.cpp). | Native expected results exercise the LATERAL profile. The shared corpus covers ordinary joined and derived operands. |
| DECIMAL, temporal and interval values | Checked scalar coordinates, rounding and bounds in [scalar tests](../../tests/scalar_tests.cpp). Typed parameters, results and reopen in [engine tests](../../tests/engine_tests.cpp). | Exact arithmetic, normalized zoned values and precision rollback in [exact scalars and windows](../../tests/sql_logic/glifistore/exact-scalars-windows.slt). |

The [advanced relational fixture](../../tests/sql_logic/common/advanced-relations.slt)
checks join multiplicity, group counts, three-valued subquery membership,
window peers and final ordering against explicit results on both engines.
The [public API integration test](../../tests/relational_integration_tests.cpp)
combines those operations with quantified arrays, JSON and token matching.
It exercises old snapshots, private writes, read dependencies and a reopened
paged file. Foreign keys and automatic storage placement remain deferred. Coverage of the admitted subset is bounded by the
fixtures, generated cases and campaign budgets. SQL:2023 conformance, recovery,
physical durability and performance have separate evidence requirements.

## Concurrent writer boundary

Distinct transactions may prepare writes concurrently and both commit from the
same starting snapshot when their observed/written tables do not conflict.
Commit validates table dependencies and merges written tables into the latest
catalog. It retains other writers' committed tables and the reader's older snapshot.
Conflicting writers terminate with `conflict`; SQL is never silently retried.

The first increment is at table granularity. Different rows in one table still
conflict. One commit mutex continues to order generation assignment, persistence
and publication, and there is one file/WAL owner. This permits parallel write
preparation and disjoint-table commit admission; it does not add parallel WAL
writers, per-record MVCC, group commit or a demonstrated throughput gain over
the reference engine.

Next increments need their own contracts and evidence: stable record identities,
per-record write sets and versions, snapshot-safe version reclamation, finer
dependency checks and a matched durability/isolation benchmark. Keep SQL logic,
concurrency schedules, fault injection and recovery as distinct evidence scopes.
