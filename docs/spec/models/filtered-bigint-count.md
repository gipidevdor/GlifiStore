# Filtered count over a bound BIGINT column

- Status: [I] implemented refinement, reviewed before source changes on 2026-11-29
- Requirements: GFS-SQL-001, GFS-OPT-001, GFS-PERF-RSS-001
- Authorities: [executor](frontend-tooling.md), [borrowed SELECT input](borrowed-select-input.md), [base-column pruning](column-statistics-pruning.md)
- Source and native witnesses: `src/execution/executor.cpp`, `tests/engine_tests.cpp`, `tests/parallel_tests.cpp`, `benchmarks/select_rss.cpp`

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
| `SourceReady → PredicateCharged` | The projection is one global `COUNT(*)` or `COUNT` of a declared nonnullable column, and the whole WHERE clause is the bound leaf. Charge ordinary evaluation work for every remaining row using checked multiplication, with three steps for comparisons and two for a NULL test. Insufficient budget enters `Rejected` with the existing limit error. The scalar-predicate refinement below covers other predicates on these projections. |
| `PredicateCharged → Reducing` | Select the signed order mask or NULL test once for the scan. A comparison against SQL NULL yields zero matches. A valid BIGINT yields exactly one order bit for less, equal or greater. Add the mask membership for the cell. Read the bound column from base, delta or private rows. |
| `Reducing → CountReady` | The accumulator equals the number of TRUE predicates over visible rows. Finish with this match count and no retained row ordinals. |
| `CountReady → Returned` | Use the admitted aggregate's existing charge, output cell and row window. Both admitted projections use cardinality only. For an ordered query, keep the existing final slice after emission. Result and work failures retain their existing outcomes. |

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

## Fully consolidated BIGINT scans

The consolidated refinement operates in `PredicateCharged`. Its source is
the contiguous predicate column of the retained base, with no logical
delta or materialized suffix. Previous pruning has already decided whether
the base can be omitted. The phase uses the admitted logical interval, which
may be empty after pruning. The reduction counts the predicate before the
unchanged aggregate, projection and result-window transitions.

| State and guard | Transition and outcome |
| --- | --- |
| `PredicateCharged`, empty interval or comparison to NULL | Return zero without touching cells. |
| `PredicateCharged`, complete base with BIGINT bounds that prove every row matches | Return the interval length. For `IS NULL`, a base with no present value contains only NULL. For `IS NOT NULL`, a base with no NULL contains only BIGINT. A signed comparison requires the absence of NULL and exclusion of every row by the complementary signed-order mask. |
| `PredicateCharged`, signed comparison on an admitted base interval | Select one standard signed comparator before traversal. Borrow just the predicate column and reduce its admitted range. Extract a BIGINT from each cell through the active variant alternative and add one when the comparison is true. NULL adds zero. |
| `PredicateCharged`, short interval, unsupported or mixed layout | Use the ordinary matcher and existing input traversal. Existing native delta admission remains available. |
| `Reducing`, successful bounded batch | Combine its disjoint integer subtotals after worker acknowledgement. |
| `Reducing`, batch unavailable or incomplete | Retire the existing batch and count the complete interval on the caller. Discard its incomplete partial values. |

The base proof uses immutable bounds built from every admitted cell.
The complement is restricted to the less, equal and greater bits for
an ordered pair of signed BIGINT values. It cannot turn a NULL into an
ordinary comparison match. The variant tag remains checked on the scanning
route. No retained buffer, cell repacking, new allocation or memory
representation assumption is needed. The completed and fallback scans
touch each admitted cell once, and constant outcomes touch no payload.
Bounds, cancellation and ownership use the existing bounded count
reduction. Logical work and the checked diagnostic order stay with
the predicate caller and the aggregate evaluator.

Verify six signed operators, reverse comparisons, nullable predicate
columns, NULL parameters, all-TRUE and all-FALSE bounds, mixed and small
inputs, and serial and concurrent callers. Native Release observations
compare the previous mask scan and the specialized comparator on the
same consolidated input, including typical selectivity and the small
threshold control. The margin over a checked variant traversal is a
local performance claim under measured work shapes.

## Scalar-predicate cardinality

This refinement shares `SourceReady` and `CountReady`. Admit the same single
direct `COUNT(*)` or `COUNT(nonnullable_column)` projection with WHERE and
without HAVING or GROUP BY. Binding, input selection and any checked
materialization precede this step. The key witness and bound BIGINT leaf keep
their existing precedence. When neither is available, the scalar transition
evaluates the full predicate through the ordinary evaluator for each logical
row in source order. The accumulator adds one for TRUE and zero for FALSE or
NULL. Reject immediately on the same predicate or work error as the existing
group scan.

After the final row, the matched count is bounded by the admitted row extent.
Neither admitted projection reads a member ordinal. `COUNT(*)` settles one
unit per matching member and the direct nonnullable count settles two. The
aggregate's expression visit retains its existing charge. An empty match set
supplies one global aggregate of zero. The same projection and window logic
applies to unordered OFFSET, FETCH, DISTINCT and ordered output. Zero FETCH
still binds expressions but returns before input selection and scanning.

For `N` visited rows, admitted predicate work `P` and `M` qualifying members,
the scalar transition uses `O(N + P)` time and constant scratch, with one
counter and no retained member array. The reference global bucket retained
`O(M)` ordinals. The nonnullable column projection also avoids re-reading
the `M` cells. Any requested input materialization keeps its original cost
and owner. There are no new input reads outside predicate evaluation, and
no additional I/O or participants. Grouped queries, HAVING, nullable operands
and computed projections keep the ordinary group path.

Verify reference parity with a computed count, including empty input, zero
and full matches, NULL predicates, mixed and materialized inputs, pinned
snapshots, output windows, the first predicate error and the exact aggregate
work boundary. Pair native Release runs on the same predicate and projection
with full-match, no-match and small-input controls.

## Direct TEXT equality [P]

After ordinary binding, a root WHERE equality or inequality between a direct
TEXT column and a non-NULL TEXT literal or parameter may use a bound ordinal
and borrowed constant. The same selection step applies to ordinary SELECT
rows, scalar-predicate cardinality and the existing grouping path. Computed,
nested or untyped operands retain their ordinary evaluation.

| State and guard | Transition and outcome |
| --- | --- |
| Bound, row reached | Charge the root and two leaf visits and read the bound cell. A NULL cell yields no match. |
| Bound, TEXT cell read | Charge the ordinary shorter operand length divided by 64 before testing exact byte equality. Apply inequality's complement to this checked Boolean. |
| Bound, budget insufficient | Return the ordinary work diagnostic before comparison. Preserve encounter order, the projection boundary and the prior result visibility rules. |
| Scan complete or rejected | Release borrowed operands with the statement; retain no pattern state or result cache. |

The constant and immutable cell are the same operands used by ordinary
comparison. Equal byte sequences are exactly the strings with ordinary
lexicographic comparison result zero, including embedded NUL or malformed UTF-8.
Binding resolves the column once. A scan of N visited rows and C compared bytes
takes O(N + C) worst-case time with constant scratch and no new allocation,
retained state, I/O or participants. Verify reversal, NULLs, binary texts,
read layouts, parameter rebinding, first work failure and an exact budget
boundary. Compare prior and candidate on present and absent TEXT filters with
both direct and computed count shapes.
