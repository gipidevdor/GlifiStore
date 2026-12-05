# Borrowed SELECT input and group keys

Reviewed prior contract for GFS-SQL-001 and GFS-PARALLEL-001. This model refines the
[SQL execution model](frontend-tooling.md) and the
[opt-in parallel SELECT materializer](parallel-select-materialization.md).
[ADR 0007](../../adr/0007-macos-first-platform-boundary.md) requires native
equivalence and measurements before a faster path becomes the default.

## State and ownership

`M = (Q, D, Σ, →, Q0, Inv, Out)` has
`Q = {Bound, ChooseInput, Scan, Group, Emit, Sort, Done, Error}` and
`Q0 = {Bound}`. Data includes the retained catalog or private candidate, table
geometry, logical row ordinals, bound expressions and column names, parameters,
group membership, work counter and owned result. Modes are direct borrowing or
explicit eligible parallel materialization. The chosen input spans, table, AST
and parameters outlive all evaluation and group comparisons. The transaction
retains the catalog for the whole call. The query returns owned row values.

The logical row order is every base ordinal followed by every delta ordinal.
A view resolves `(row, column)` to `base.columns[column][row]` within the base,
otherwise to the corresponding delta row after subtracting the base count.
In materialized mode the joined rows form the same sequence and use a row-only
view. UPDATE can use a row-only view while evaluating simultaneous assignments.
DELETE can evaluate its predicate against the retained base and delta directly.

## Direct projection binding

Reviewed prior refinement for GFS-SQL-001 and GFS-PARALLEL-001. A SELECT
owns one vector of projection entries from binding through synchronous
evaluation. Each entry is either a borrowed expression or the bound ordinal
of a direct column. Star expansion already supplies ordinals.

| State and guard | Action and successor |
| --- | --- |
| Bind an explicit direct column at its normal projection position | Resolve its name against the retained schema and validate its type. Record the ordinal. Unknown names reject at the same point as ordinary expression binding. |
| Bind any other projection | Keep the original expression and apply its existing binding and diagnostics. Column aliases and projected ORDER BY names are formed from the original syntax. |
| Validate grouped projections | Check a direct column using its bound schema name. Traverse other expressions in their existing order. |
| Emit a direct projection | Charge one unit at the original projection position. Borrow the stable cell at the bound ordinal, check its extent against the result allowance, then acquire the result cell. While a lateral supplying frame is active, TEXT copies also charge the shared work counter. Ordinary expression evaluation and its errors retain their prior ordering. |
| Batch eligible fixed-width direct projections | Borrow the same immutable descriptors until workers join. The existing shape, size, budget and fallback checks remain authoritative. |

The admitted ordinal identifies the same value in borrowed, materialized and
checked paged row views. Duplicate source columns retain separate result
positions. The input snapshot and descriptor vector outlive every reference.
No AST node is changed during binding. Copies carry the same NULLs, bytes,
typed values and error precedence. Rejected binding or evaluation discards
only the private result. The refinement requires serial and batched checks
across mixed input, paged point queries, aliases, grouping and pagination.
Paired native measurements can isolate repeated direct projection lookup
by holding the input geometry and returned cells fixed.

### Aggregate classification during binding

Status [I] implemented refinement. During the existing ordered binding of
projection expressions, record whether the binder has visited a supported
aggregate node in the current SELECT block. A newly bound subquery has its
own bindings. An aggregate in that block cannot classify the caller as
grouped. After projection and WHERE binding, use the collected fact or
the presence of HAVING to select the ordinary aggregation mode. Row
grouping validation and HAVING binding follow at their prior positions.

The fact adds constant auxiliary space per binding and constant work at each
admitted aggregate visit. The former classification pass could revisit every
projection node. Qualifiers, errors in skipped expressions and the original
execution work charges remain checked at the same boundaries. The
[engine witnesses](../../../tests/engine_tests.cpp) exercise an unchosen
CASE arm establishing a global group on empty input and a scalar subquery's
aggregate leaving its outer SELECT ungrouped.

## Guarded transitions

| From and guard | Action and successor |
| --- | --- |
| `Bound` and bindings admit zero FETCH | Return the empty owned result in `Done`, without choosing an input or starting workers. |
| `Bound → ChooseInput`, opt-in absent, one worker, no column base, or below threshold | View the stable base and delta directly. Check their combined ordinal extent before scanning. |
| `ChooseInput`, eligible opt-in batch can start | Reuse the existing parallel materializer and wait for all callbacks. On success view the joined row vector. Propagate the documented non-admission errors. |
| `ChooseInput`, startup returns `busy` or `limit`, or batch admission returns `busy` before callbacks | Use the direct view. Busy batch admission may transiently allocate private row descriptors before the attempt. No cell copies are required for fallback. |
| `Scan`, ordinary SELECT | Visit logical ordinals in order, evaluate WHERE, advance OFFSET only for selected rows, then emit or stop after the last unordered FETCH row. |
| `Scan → Group` | Evaluate WHERE in ordinal order. Grouped queries charge then compare borrowed key cells in GROUP BY column order and store member ordinals. A base-only input with one dense BIGINT key compares signed native cells in the same map comparator, with the same per-comparison work. Preserve the first selected ordinal as the representative of equivalent keys. |
| `Scan → Group`, aggregate without GROUP BY | Keep the single aggregate bucket, including for empty input. Key comparison has zero columns and never accesses a representative cell. |
| `Group → Emit` | Iterate groups in the same lexicographic Value order as owned vector keys. Evaluate aggregate members in input order. An empty aggregate bucket has no current row. |
| `Emit → Sort → Done` | Retain existing owning projection, result bounds, ORDER BY comparison/work accounting and slice behavior. Return no borrowed cells. |
| Active state → `Error` | Preserve existing checked SQL rejection and input immutability. Release private output and groups. Work previously spent on serial row materialization or group-key copies was not a SQL work charge. |

## Invariants, progress and refinement

- **BSI-01:** every visited ordinal is strictly within the checked logical
  extent and identifies the same typed values as the reference materializer.
  Catalog validation supplies per-column and delta row geometry. No input cell
  is moved or overwritten by SELECT. No view survives catalog release.
- **BSI-02:** under the admissible Value domain, the group comparator has the
  same lexicographic ordering and equality as `std::vector<Value>`. It compares
  variants using their ordinary comparison, including NULL type ordering and
  finite REAL semantics. Stable inputs keep map ordering valid for its lifetime.
- **BSI-03:** default input traversal allocates no whole-table row vector.
  Group keys borrow source cells and grouping scratch consists of ordinals,
  group node metadata and the bound column list. Evaluated values and final
  rows still own data at the established expression and result boundaries.
  Grouping and ORDER BY can still retain data proportional to cardinality.
- **BSI-04:** borrowing preserves checked evaluation order, work charges under
  the same resource policy, NULL behavior, aggregate reduction order, ordering
  rules and output ownership. Eliminated allocations can change resource
  outcomes. Resource errors from accepted parallel batches still cross the
  existing join boundary.

Refinement maps each borrowed slot to the equivalent value in a hypothetical
base-then-delta materialization. For grouping it also maps each representative
to its key tuple and each member ordinal to the same reference row. Witnesses
compare exact rows and errors on mixed input, group identity and order, empty
aggregates, pinned snapshots, and matching serial/parallel execution. Native
benchmarks should distinguish latency from resident memory and keep result and
dataset sizes fixed in each comparison. Whole-query RSS can include the owning
catalog, allocator, results, groups, sorting and components outside this view.

The implementation uses `InputRows` as a borrowed resolver in `executor.cpp`.
`select` owns its optional materialized rows and group map. Its synchronous
`Evaluation` contexts borrow the resolver and carry the current ordinal. The
map holds representative and member ordinals, keeping its comparisons within
the same stable input. The parallel helper returns an empty optional only when
the operator can use the stable direct view without worker effects.

## Contiguous aggregate group and COUNT(*) charging

This prior refinement keeps aggregate expression visitation and its checked
work limit. In `Scan → Group`, an aggregate without WHERE or GROUP BY uses one
group over the entire logical ordinal range `[0,N)`. The absent predicate
selects every input row without evaluating an expression or charging work. The
range representation therefore retains the same group and row order without
allocating a member vector. Empty input still produces one empty aggregate
group without a current row. Filtered or grouped paths keep indexed members.

Each aggregate interface borrows either a contiguous extent or the established
ordinal span until its synchronous evaluation ends. Walking a contiguous group
uses the loop position as its row ordinal. Walking an indexed group resolves
the same position through its borrowed span. Neither representation adds a
new public guard or a result-owner lifetime.

For `COUNT(*)`, `evaluate` first makes the usual unit expression charge and
checks the aggregate context. Its per-member branch previously charged one
unit and incremented the count without reading any cell. The bulk branch
charges exactly the group cardinality at that same aggregate expression and
returns that cardinality. If the remaining budget is insufficient, it returns
the same `limit` error before any subsequent expression can run. The difference
in the private counter after this discarded result is unobservable. The
existing admitted table row bound fits BIGINT. The
[contiguous column count](contiguous-column-count.md) refinement charges two
steps per member and reads the bound column directly for a plain `COUNT(column)`
over a nonempty contiguous group. Other aggregates and other `COUNT` expressions
continue visiting and charging their members individually.

For eligible work, the [parallel SELECT scan](parallel-select-scans.md) computes
eligible counts on this same borrowed input. The caller charges the same
per-expression work before starting a scan and consumes the joined total.

`GroupRows` borrows a membership span or represents a contiguous extent.
`select` supplies the extent for the single unfiltered global group and spans
for other groups. `evaluate` resolves one ordinal at a time for an aggregate
over cells. Its star branch uses the same aggregate work counter in one charge.

## Private mutation input [I]

This refinement covers INSERT validation and UPDATE input ownership. The
production mutable `run_statement` caller in `src/core/database.cpp` constructs
an exclusive candidate by copying the transaction's visible catalog. That copy
shares immutable base segments and [delta blocks](delta-row-ownership.md). It remains
unpublished through execution and count-only validation. Direct internal calls
must supply an exclusive mutable catalog and follow FE-EXEC-4's private failure
contract. The DELETE refinement below defines its separate scan and install steps.

| Transition | Guard, effect and outcome |
| --- | --- |
| `Bound → Validate`, INSERT | Complete existing VALUES evaluation, coercion and delta append. Borrow the stable base and candidate delta via `InputRows`. |
| `Bound → Scan`, UPDATE with no base | Resolve the private candidate's delta through a row-only view. Its row shape and count stay stable during the scan. |
| `Bound → Scan`, UPDATE with a base | Check the combined row extent and reserve the directory of an empty private successor delta. Borrow the original base and delta while preparing that successor. |
| `Scan → Scan`, UPDATE | Visit one logical ordinal. Use the existing WHERE and work charge. For a selected row, evaluate and own every coerced assignment from the original row. With a base, copy that ordinal's cells directly into its successor block and install the staged values there. With delta-only input, detach its block if inherited and move the staged values into that private row. |
| `Scan → Validate`, UPDATE | Check the completed private row view after evaluating all predicates and assignments. |
| `Validate → Accepted` | Check existing row/cell bounds, then row widths, values and primary-key uniqueness in the existing row-major order. A base-backed UPDATE installs the validated successor delta and releases its base. A delta-only UPDATE retains the same delta owner. INSERT keeps its base and delta layout. Return the existing affected count. |
| `Bound/Scan/Validate → Rejected` | Return the existing checked error or follow the existing exceptional exit. Destroy all borrowed views and staged values. A delta-only UPDATE may have changed earlier rows in this private candidate. The Database discards a rejected candidate and retains the transaction's last successful catalog. |

A base-backed UPDATE owns its successor delta privately until validation. Its
expressions read cells from the current input ordinal, and each ordinal is
visited once. Earlier replacements therefore do not supply input to later
rows. A native BIGINT slot takes its checked signed value directly, and a
generic slot copies the corresponding input cell. Such borrows expire inside
the copy. The successor remains local while partially filled and disappears
on rejection or allocation failure. Each visited row retains the old work
charge, assignment order and final constraint-validation order. Allocation
failure can occur at a different point because the complete temporary row
array is eliminated.

For `N` input rows, `C` columns and `S` encoded input TEXT bytes, rebuilding
the complete row layout writes `Ω(N C)` cells. Direct successor construction
copies `O(N C + S)` input data and owns `O(N C + S + S_new)` retained cell data,
where `S_new` is the admitted replacement text. Additional staging consists
of legal assignment values, one cell scratch and directory/block preparation,
bounded by the schema and existing snapshot limits. It performs no file I/O.
Predicate and assignment evaluation, final primary-key validation including
its membership fallback, and pinned earlier owners retain their existing bounds.

The mutable owner, borrowed row view and staged assignments remain local to
one synchronous execution. Predicate and assignment code accesses the current
row only. Stable row shape and the owned assignment values keep every accessed
cell live until its consumer completes. INSERT validation checks the cells in
base-then-delta order, with the same key set and error precedence as the owning
row list. Catalog row geometry is an executor input precondition. The final
parameter-count check and existing catalog-wide validation precede installation.

Refinement compares logical visit order, work charges, typed values, selected
rows, affected counts, and accepted layouts against the owning materialization.

### Private mutation staging bounds [I]

This refinement uses the existing private statement candidate and the same
ownership, memory/file modes and synchronous execution as the enclosing model.
The admitted catalog bounds existing row and cell geometry and has a positive
width for every table. The SQL parser supplies an owning statement and the
executor borrows its values and caller parameters for the call.

| State and guard | Transition and outcome |
| --- | --- |
| `Bound`, INSERT column names resolved and the existing per-table row check passed | Compare submitted rows with the remaining per-table cell allowance divided by schema width. Every inserted row retains one cell per schema column, including unspecified NULLs. A batch that would exceed 30,000,000 cells returns `limit` before allocating or evaluating a row. Otherwise enter the existing row evaluation and validation states. |
| `Scan`, UPDATE has evaluated and coerced a selected assignment | Keep a private counter of the raw TEXT bytes retained by assignments to the current and earlier rows. If adding a TEXT value would exceed 64 MiB, return `limit` before installing it and before any further assignment or row. Otherwise account for the value and complete normal row staging. |
| `Validate`, accepted geometry and staging | Apply existing schema, key, catalog byte and catalog-wide cell checks before installing a working catalog. |
| `Rejected` | Discard the candidate and any borrowed views. Earlier successful statements, published rows and file bytes retain their existing visibility and lifetime. |

The UPDATE lower bound excludes stored cells outside the assignments and
the encoded overhead of all values. Each selected row is visited once and
duplicate assignments are rejected during binding, so a counted TEXT value
cannot be overwritten later by the statement. A replacement value is owned
before it is counted, with at most one extra admitted TEXT value above the
accounted bound. This counter does not bound total process memory or already
admitted snapshot ownership. Tests compare successful and rejected mutation
results, including a too-wide INSERT with a later VALUES error, a prior
assignment error before TEXT exhaustion, and a later evaluation error after
exhaustion. The known dimension error follows column and row admission and
precedes VALUES evaluation. UPDATE retains expression and coercion order
through the first provable resource rejection. The whole-catalog guards keep
their existing authority. No additional persistence or synchronization is
introduced. Trace these checked statement outcomes to `GFS-SQL-001` and
`GFS-TX-001` with native engine evidence for `src/execution/executor.cpp` and
`tests/engine_tests.cpp`. Total concurrent memory admission stays open.

## GROUP BY comparison work [I]

The existing GROUP BY comparison now uses the statement work budget with the
same charge as ORDER BY. Every visited key examines two stable cells. Charge
one unit for the key and one additional unit per complete 64 bytes of the
shorter value when both cells contain TEXT. An insufficient balance rejects
before comparing that key or appending the current ordinal. A comparison of
the empty key used by a global aggregate has zero charge. Evaluation and
grouping share the 10,000,000-unit budget throughout the statement.

The ordering of successful comparisons depends only on typed value contents.
The counter is private and does not change their order or equality. A rejected
comparison or allocation discards the private map, groups and output before
returning. Lookup order and accounting depend on the standard library's
balanced-tree implementation, as ordering work depends on its sort.

Verify an admitted query and a grouped TEXT fixture where the work spent on
keys pushes an otherwise admitted set of aggregates over budget. Compare
accepted rows, NULL grouping, first representatives and member order with the
existing scalar semantics. Preserve lookup errors before evaluation and zero
FETCH after binding.

## Borrowed DELETE input [I]

DELETE enters `Bound` after its existing predicate and parameter binding. It
holds one unpublished catalog candidate and uses a stable `InputRows` borrow
of base followed by delta. Its row scan visits and charges WHERE once per
ordinal in the same order as eager materialization. Before the first selected
row, advance over the retained prefix without owning any cells. When the scan
finds a deletion, prepare local survivor rows in their original order. Copy
each survivor's cells directly into its private successor delta block. Complete
all borrowed reads before installing that delta and releasing the base.

If a delta-only input has no selection, return zero affected rows with its
already admitted delta owner. A retained base still follows the existing
successful DELETE layout transition and installs survivors as a row delta,
including when no row is selected. With a retained base and no deletion, the
entire input is the survivor prefix and goes directly into the successor.
For `K` survivors with `C` columns and `S_kept` TEXT bytes the copy takes
`O(K C + S_kept)` time and retains that much cell data, in addition to the
ordered predicate scan. Storage preparation retains one cell scratch and the
admitted directory/block metadata. No file I/O occurs in the rebuild.
The empty survivor set needs no row allocation. An evaluation or allocation
failure discards local survivors and
leaves the candidate's old inputs intact. Public write-set registration,
parameter-count checks, count-only catalog validation and publication remain
under the same transaction authority. A delta-only no-op still observes and
writes its table for conflict validation.

Refinement compares valid results and affected counts, base and delta order,
private failure after an earlier match, snapshot readers, and final layout
with eager materialization. Retain matched measurements for empty, partial
and full deletion on the same stable input before promoting a faster default.
The public failure outcome must retain the exact prior working catalog and
published snapshot even after failure on a later row or final key validation.
Allocation failures can differ when an eliminated copy would have failed.
The ownership change affects neither commit nor recovery. No lock or additional
thread is introduced. The existing count, value and work bounds apply. Witnesses
cover a rejected UPDATE after an earlier private row was modified, simultaneous
assignments, mixed-layout INSERT uniqueness and exact successful values.
