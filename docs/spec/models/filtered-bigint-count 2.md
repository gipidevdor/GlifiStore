# Filtered count over a bound BIGINT column

- Status: [I] implemented refinement, reviewed before source changes on 2026-11-29
- Requirements: GFS-SQL-001, GFS-OPT-001, GFS-PERF-RSS-001
- Authorities: [executor](frontend-tooling.md), [borrowed SELECT input](borrowed-select-input.md), [base-column pruning](column-statistics-pruning.md)
- Intended source and native witnesses: `src/execution/executor.cpp`, `tests/engine_tests.cpp`, `benchmarks/select_rss.cpp`

Use `M=(Q,D,Σ,→,Q0,Inv,Out)` from the
[operational model](../operational-model-v1.md). The states are `Bound`,
`SourceReady`, `PredicateCharged`, `Reducing`, `CountReady`, `Returned` and
`Rejected`, with `Q0={Bound}`. Data consists of the already-bound query,
the existing row input, a candidate bound leaf predicate, the first unpruned
logical row ordinal, statement work budget, match count and result window.
The existing owner retains base and delta input, or private materialized rows,
through the synchronous call. The reduction borrows its input and allocates
no match vector.

| Transition | Guard, effect and outcome |
| --- | --- |
| `Bound → Returned` | Existing zero-FETCH handling returns an empty result after binding and window validation. |
| `Bound → SourceReady` | Choose borrowed or private materialized input as before. Resolve a candidate leaf predicate after ordinary expression binding. It takes a BIGINT column with a BIGINT or NULL literal or parameter on the other side of a supported signed comparison, or a BIGINT column `IS [NOT] NULL`. Normalize reversed inequalities to column-left form. |
| `SourceReady → SourceReady` | In ordinary borrowed mode, apply existing BIGINT whole-base exclusion with the same normalized operation and the same per-row logical work. The proof must exclude every base match. |
| `SourceReady → PredicateCharged` | The projection is exactly one global `COUNT(*)` and the whole WHERE clause is the bound leaf. Charge ordinary evaluation work for every remaining row using checked multiplication, with three steps for comparisons and two for a NULL test. Insufficient budget enters `Rejected` with the existing limit error. Other shapes continue through ordinary SELECT. |
| `PredicateCharged → Reducing` | Select the signed order mask or NULL test once for the scan. A comparison against SQL NULL yields zero matches. A valid BIGINT yields exactly one order bit for less, equal or greater. Add the mask membership for the cell. Read the bound column from base, delta or private rows. |
| `Reducing → CountReady` | The accumulator equals the number of TRUE predicates over visible rows. Finish with this match count and no retained row ordinals. |
| `CountReady → Returned` | Use the existing `COUNT(*)` aggregate charge, output cell and row window. This projection uses cardinality only. For an ordered query, keep the existing final slice after emission. Result and work failures retain their existing outcomes. |

The bound expression has no fallible leaf work after parameter and schema
validation, apart from the statement budget. The base omission and charged
suffix together account for each logical row. All NULL comparison outcomes
contribute zero. `IS NULL` and `IS NOT NULL` must evaluate the cell tag for both
base and delta. A numeric mask sets precisely the order bits that satisfy the
normalized operator. Each BIGINT emits one of those three bits and contributes
one only when the bit belongs to the mask. Signed comparisons guard access to
the active integer alternative. The guard preserves
the variant's object-lifetime contract, including NULL. No native
`std::variant` representation is assumed. The
accumulator is bounded by the admitted input size, and sign comparisons perform
no subtraction or floating-point conversion. Snapshot lifetime, result
ownership, aggregate evaluation order and query limits continue to use the
existing contracts.

The operation is bounded by the logical rows, borrows all inputs, and performs
no concurrent work, lock, I/O or retry itself. A base skip or NULL constant can
remove computation while preserving the logical charge. Verification compares
all operators, operand directions, mixed/pruned and empty input, signed extrema,
NULL parameters, absent and partial windows, and grouped and incompatible
fallback. The single filtered count fits the statement work budget under the
row limit. The existing multiple-projection regression still reaches the exact
statement work boundary through the shared pruning admission and generic path.
The native matched benchmark runs the identical parsed query and fixture
through the reference and reduced paths. The Apple Clang 21 arm64 Release base
loop for `IS NULL` uses SIMD tag comparison and addition. The inspected signed
comparison uses conditional selection and a mask test before accumulating the
result, with the variant tag guard before loading an integer. Both loops retain
their bounds checks. The 2026-11-29 mask amendment was reviewed before enabling
it. It shares one signed loop across all six operators. Native controls for
paged SELECT and grouped aggregation inform the code-size and latency tradeoff.
