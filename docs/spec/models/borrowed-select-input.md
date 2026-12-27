# Borrowed SELECT input and group keys

Reviewed prior contract for GFS-SQL-001 and GFS-PARALLEL-001. This model refines the
[SQL execution model](frontend-tooling.md) and the
[opt-in parallel SELECT materializer](parallel-select-materialization.md).
[ADR 0029](../../adr/0029-apple-only-product.md) requires native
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

### Execution-private bound scalar roots

The ordinary binder checks every expression occurrence in its original
position. When preparing a SELECT it may retain a bounded sequence of
typed local column descriptors from those same successful visits. A
descriptor records the exact syntax occurrence, resolved source ordinal,
domain and nullability under the current prepared schema. The first eight
descriptors fit in private inline storage; a larger optional capture can
spill into a bounded vector. It adds no second name lookup. The parsed AST and its shared children remain immutable;
its labels, syntax admissions and all parameter checks still use the
original authority. Optional capture failure discards the lowering attempt
without changing binding or its first diagnostic.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Existing complete binding succeeds | Normalize the private descriptors by syntax identity, requiring equal bindings for repeated occurrences. | One qualified local scalar descriptor array, or ordinary evaluation. |
| Ungrouped, unranked local SELECT, computed projection or ordinary generic residual chosen at its scan boundary | Traverse its complete syntax, allowing only operations whose evaluator neither depends on original node identity nor captures another source. Clone only the paths containing bound local leaves. A private bound-column leaf carries its index into the typed descriptor array; literals and unchanged branches retain their existing owners. Specialized predicate paths do not acquire a lowered root. | Same expression structure and operand order, with direct ordinal reads. |
| Unsupported syntax, optional allocation decline or lowering cap | Discard the private attempt and choose the ordinary root. | Original checked expression. |
| Evaluate an admitted root | Charge the same node visit and nesting guard, then read the exact bound ordinal from the active input. Invoke the existing scalar evaluator with the same child order, NULL, comparison, numerical and fallible operation rules. | Identity of the ordinary typed value or first rejection. |

The lowered roots and descriptors live only with their `PreparedSelect`;
they never modify or survive independently of the parsed statement, current
schema or parameter binding. The prepared source, input rows and private
root remain live until each borrow finishes. The ordinary syntax continues
to drive direct predicate/window specialization and projected column-lane
discovery. When a paged column projection compacts its active schema,
remap the descriptor ordinals through the same checked source-to-projected
lane map as every direct projection before lending rows. Descriptor indices
and original syntax remain stable. Identity-sensitive subqueries, ranking and JSON-path bindings,
aggregate or correlated roots remain ordinary. Group table remapping cannot
reinterpret a local bound ordinal because grouping is outside this lowering.
Every reached evaluation still checks the same logical work prefix and
operator diagnostic order, including short-circuit branches, skipped
projection cells and result-size failures. Private optional allocations
are neither SQL work debits nor new required rejection points.

For at most 4,096 visited scalar nodes, the temporary descriptors, traversal
and path clones have O(E) retained storage, plus at most 256 KiB of copied
syntax text, and O(E log(E+1)) preparation work using the exact occurrence order
index. The final leaf read uses O(1) checked ordinal addressing independent
of schema width and name length. The owning AST and every nonlocal or
unadmitted operation retain their existing bounds. The failed optional
attempt adds only this bounded preparation before ordinary evaluation.
Verify exact ordinary/native rows and error precedence on renamed, repeated
and wide columns, NULL and binary TEXT, nested CASE/row predicates, zero
FETCH, competing errors, paged output, distinct parameter bindings and
immutable snapshot owners. Preserve first binding and work failures on a
declined or exhausted preparation.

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
| `ChooseInput`, row materialization exhausts allocation | Discard private materialization and return `limit`. Preserve the code if the diagnostic text cannot allocate. |
| `ChooseInput`, startup returns `busy` or `limit`, or batch admission returns `busy` before callbacks | Use the direct view. Busy batch admission may transiently allocate private row descriptors before the attempt. No cell copies are required for fallback. |
| `Scan`, ordinary SELECT | Visit logical ordinals in order, evaluate WHERE, advance OFFSET only for selected rows, then emit or stop after the last unordered FETCH row. |
| `Scan → Group` | Evaluate WHERE in ordinal order. Grouped queries charge then compare borrowed key cells in GROUP BY column order. Store member ordinals or an admitted cardinality. An admitted single native BIGINT key may be read once per matching input ordinal and used as a signed map key. Preserve the first selected ordinal as the representative of equivalent keys. |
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
| `Scan → Scan`, UPDATE | Visit one logical ordinal. Apply the existing WHERE and work charge. For a selected row, evaluate and own every coerced assignment from the original row. With a boxed base-backed successor and at least one TEXT assignment, copy only unassigned cells into the fresh row, then move the admitted replacements into their destinations. Other base-backed rows use the ordinary direct copy. With delta-only input, detach its block if inherited and move the staged values into that private row. |
| `Scan → Validate`, UPDATE | Check the completed private row view after evaluating all predicates and assignments. |
| `Validate → Accepted` | Check existing row/cell bounds, then row widths, values and primary-key uniqueness in the existing row-major order. A base-backed UPDATE installs the validated successor delta and releases its base. A delta-only UPDATE retains the same delta owner. INSERT keeps its base and delta layout. Return the existing affected count. |
| `Bound/Scan/Validate → Rejected` | Return the existing checked error or follow the existing exceptional exit. Destroy all borrowed views and staged values. A delta-only UPDATE may have changed earlier rows in this private candidate. The Database discards a rejected candidate and retains the transaction's last successful catalog. |

A base-backed UPDATE owns its successor delta privately until validation. Its
expressions read cells from the current input ordinal, and each ordinal is
visited once. Earlier replacements therefore do not supply input to later
rows. A native BIGINT slot takes its checked signed value directly, and a
generic slot copies the corresponding input cell when it is retained. The
boxed TEXT refinement records assigned columns in a single schema-bounded
bitmap after binding has completed. It is reused for every selected row.
Only the selected row's RHS values own replacements, and those values are
complete before any write begins. Unselected rows keep all their cells.
Such borrows expire inside the copy. The successor remains local while
partially filled and disappears on rejection or allocation failure. Each
visited row retains the existing work charge, assignment order and final
constraint-validation order. Allocation requirements can differ because
construction avoids copying discarded values.

For `N` input rows, `C` columns and `S` retained input TEXT bytes, rebuilding
the complete row layout writes `Ω(N C)` cells. Direct successor construction
copies `O(N C + S)` input data and owns `O(N C + S + S_new)` retained cell data,
where `S_new` is the admitted replacement text. The boxed TEXT refinement
excludes all overwritten bytes from `S`, even with an older base pinned.
Its bitmap occupies one bit per possible schema ordinal under the existing
column limit and requires linear work in the number of bound targets. Additional staging
consists of legal assignment values, one cell scratch and directory/block
preparation, bounded by the schema and existing snapshot limits. It performs
no file I/O. Predicate and assignment evaluation, final primary-key validation
including its membership fallback, and pinned earlier owners retain their
existing bounds.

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

### Native single-key grouping

| From and guard | Action and successor |
| --- | --- |
| `Scan → Group`, reviewed native library configuration and one key column in a native row delta without a base or a dense signed base column without delta rows | Select a signed map key. Bind its ordinal once; shape admission is enforced by the retained owner. Empty inputs have no key reads. |
| `Group`, an unfiltered input or a predicate selects a logical row | Read that row's signed key once. An unfiltered native input visits the dense key column or walks consecutive live delta runs in logical order. Other shapes use per-row addressing after the predicate. Insert through the existing map lookup and append the ordinal to the selected membership vector. Each comparison charges one unit at its existing position. |
| `Group → Emit`, grouping completed | Iterate keys in signed order. Use the first surviving member as the representative and retain every member in encounter order. |
| `Group → Error`, incomplete comparison budget or allocation | Discard the private groups and borrowed access. Preserve the checked diagnostic and immutable input. |

The path uses the reviewed Apple arm64 machine, compiler, SDK and libc++
configuration from the [ordering work witness](ordered-bigint-range-select.md#exact-sort-work-on-the-qualified-native-library).
Both key routes call `operator[](const key_type&)` with a nontransparent charged
comparator. In the reviewed libc++ implementation this inserts through the
same `__tree` search and rebalancing. These depend on comparator results and
prior insertions. Signed key order and equality match the ordinary BIGINT
cell comparison, so each selected row preserves the comparison sequence and
checked budget. Reading an admitted native key has no checked effect before
the first comparison. Other library configurations, mixed segments, nullable
or boxed keys, materialized rows, and multiple key columns retain the
ordinal-key map.

For `M` matching rows, `G` groups, `B` live runs and `H` gap intervals, a
filtered packed input resolves `M` keys in `O(M (1 + log(1 + H)))` worst-case
work. An unfiltered packed input reads all `M` keys in
`O(M + B * (1 + log(1 + H)))` work. A dense input reads keys in `O(M)` work.
The native map carries out `O(M log(1 + G))`
constant-size signed comparisons. The ordinary map may resolve both row
locations at each comparison. Both maps retain `O(G)` keys. Ordinary membership
retains `O(M)` ordinals with amortized geometric storage. There is no extra input
traversal, I/O or participant. Declined admission costs a fixed number of
layout checks. Check fully signed extremes, skew, visible gaps and a pinned
snapshot, mixed storage, and equality against the ordinary boxed path.
The foundation test compares every ordered operand pair between the two map
instantiations at several key cardinalities, including signed extremes.

### Group cardinality and representative

| From and guard | Action and successor |
| --- | --- |
| `Bound → Scan`, explicit grouping, qualified comparison library, no HAVING or active ranking, every bound projection is a direct grouping column or `COUNT(*)` | Store the first surviving ordinal and the member count in each private group node. Use the same key route as the ordinary membership map. |
| `Scan → Group`, WHERE selects a row | Perform the existing map lookup in input order. Initialize the first representative once and add one to the cardinality. The checked input extent bounds every cardinality. |
| `Group → Emit`, grouping completed | Iterate the same sorted keys and evaluate using the existing representative and a count-only `GroupRows`. Direct columns read the representative. Each star count charges and returns the cardinality. No bound expression can request a member ordinal. |
| Active state → `Error` | Discard private grouping and result state on rejection. WHERE evaluation, comparison operands and work, output evaluation, and pagination retain their existing sequence. |

The qualified `__tree` lookup and rebalance depend only on key and comparator,
so changing the mapped value within either key route preserves each charged
comparison. Other library configurations, expressions that can visit group
members, and HAVING or active ranking use the existing membership path. The
shape check costs at most one pass over the already bound projections. For `M`
selected rows and `G` groups, the admitted path keeps `O(G)` retained grouping
storage and adds `O(1)` work per successful lookup. Key comparison costs and
the `O(M log(1 + G))` comparison bound are unchanged. Output storage, I/O and
participant counts are unchanged. Verify skew, nullable and signed keys,
mixed input owners, offset and fetch, and work rejection against ordinary grouping.

### Repeated native group keys

| From and guard | Action and successor |
| --- | --- |
| `Bound → Scan`, an unfiltered native key scan with cardinality-only membership, at least one full native row block, and qualified comparison work | Create a fixed direct-mapped lookup cache of sixteen slots. Its entries borrow the private grouping map. |
| `Scan`, key and tree generation hit | Charge the exact comparator count recorded by an ordinary lookup for this key in this generation. Update the same node. |
| `Scan`, cache miss | Perform the qualified map lookup. A newly inserted node changes the generation and invalidates earlier entries. An existing node leaves the tree unchanged and can record its lookup comparison count in an unoccupied slot for this generation. |
| `Scan`, the tree exceeds sixteen distinct keys | Stop trying cached lookups and use the ordinary map for the rest of the scan. Collision alone is an ordinary miss. |
| `Scan → Rejected`, charge unavailable | Keep the same work diagnostic at the same input ordinal before changing its membership. Failure discards the private map and cache. |

A qualified lookup of an existing signed key traverses the same comparator
operands on an unchanged libc++ tree. Each comparison costs one work unit
and has no other checked effect. Replacing those charges with one debit thus
preserves acceptance and the first diagnostic even when an individual
comparison would exhaust the counter. Only insertions can change this private
tree shape. Old nodes remain alive until emit, and no cache entry can be reused
after a new insertion or outside the current query. Verified full-key equality keeps
collisions benign even at signed extrema. Cardinalities, first
representatives, output order, and all later checks keep the ordinary map
contract. The cache uses `O(1)` auxiliary space. Hits take constant time and
misses have the existing map bound. The worst-case comparison bound remains
`O(M log(1 + G))` with no extra traversal, I/O, or participant. Verify the
exact charged total at the work boundary and check cache miss, insertion,
collision, fragmented native runs, dense columns, and high-cardinality fallback.

### Dense group counts with a complete key interval

The existing cardinality-only cache can settle a prefix of a consolidated
column's remaining rows together. Admit an unfiltered dense non-null BIGINT
column with no delta and derive an inclusive range of at most sixteen keys
from the immutable segment's bounds. The unsigned difference of the signed
endpoints preserves the exact width across zero and at the signed extrema.
Consecutive signed keys in this range occupy distinct cache slots, so the dense
lookup needs only a generation match. Other layouts keep the general key cache.

| From and guard | Action and successor |
| --- | --- |
| `Scan`, bounded dense range | Use ordinal-ordered lookups for at most one row block while learning the ordinary comparator counts. A new group clears the count of certified slots along with the generation change. |
| `Scan`, the current generation has a certified slot for every key in the range | The complete key range proves the tree cannot acquire another node. Admit a suffix prefix whose length times the largest recorded comparator charge fits the remaining budget. Count occurrences by cache slot and apply the exact weighted charges and cardinalities. A singleton range supplies its cardinality from the admitted extent. |
| `Scan`, incomplete calibration or remaining rows beyond the admitted bound | Continue the existing ordinal-ordered lookup at the next unvisited row. The original loop owns any work rejection. |

Every cached node already owns its first representative. The batched prefix
contains no expression evaluation, allocation, or checked work rejection.
The cap proves that the weighted charges fit with no overflow, so combining
them preserves the budget at the next ordinal. The ordinary suffix retains
the first rejected ordinal when the total charge exceeds the budget. The
algorithm visits each key at most once and uses sixteen counters. Failed
calibration costs at most one block of ordinary work and constant metadata
checks. Group emission retains signed ordering and the existing pagination.
Verify contiguous and gapped signed ranges, both signed extrema, singleton
input, and ordinary work rejection after a charged dense prefix.

### A single global group after a filter

An aggregate without grouping columns has exactly one group, including an
empty group. Its state can own the member ordinals directly. The ordinary
predicate visits rows in logical order and retains the same evaluation and
diagnostic sequence before HAVING, projection and output.

| State and guard | Action and successor |
| --- | --- |
| `Bound`, local filter comparison against an already bound BIGINT or NULL and a native row delta without a base | Admit the typed scan only when all existing predicate work fits. Bind the comparison and column once. Otherwise use ordinary predicate evaluation. |
| `Scan`, admitted native filter | Charge the complete predicate traversal and borrow one native block run at a time. Compare signed cells in logical order across gaps. A NULL comparison or a non-nullable `IS NULL` excludes all rows. `IS NOT NULL` includes the whole delta. |
| `Scan`, selected row continues the initial logical prefix | Increase the group count. Keep the identity member range implicit. |
| `Scan`, selected row follows an excluded ordinal | Materialize the admitted prefix once, then append this and subsequent matches in encounter order. |
| `Group` | Use the first match as the representative, or the empty-group sentinel. Supply the same ordered membership to HAVING, aggregates, ranking and output. |
| `Rejected` | Discard private membership. Ordinary evaluation owns insufficient-work and predicate failures. Any later aggregate reports its existing first ordered arithmetic or work failure. |

After binding, admitted native comparisons cannot raise a row diagnostic.
Charging the proven available WHERE budget before traversing those cells
therefore leaves all later charges at the same balance. An ineligible plan
does constant admission work and retains the original predicate evaluation.
For `R` rows, `M` matches, `B` visited native block runs and `H` deletion
gaps, the scan takes `O(R + B * (1 + log(1 + H)))` worst-case work. A sparse
result owns `O(M)` ordinals, with amortized geometric growth. A result
forming an initial prefix takes constant auxiliary space. The native scan
and ordinary predicate both finish before any aggregate evaluates. No extra
participant, input traversal or I/O is required. Check signed limits, empty,
prefix and sparse membership, gap boundaries, boxed fallback, and the first
arithmetic failure with a later compensating member.

### Direct filtered BIGINT sum

| State and guard | Action and successor |
| --- | --- |
| `Bound`, local signed filter and one bound `SUM(BIGINT column)`, admitted input, no GROUP BY, HAVING, ranking, DISTINCT, ordering, positive OFFSET or existence check, and complete WHERE work fits | Bind the sum column once. Admit a native BIGINT delta without a base, or an immutable base with two dense non-nullable operands and an empty delta when parallel materialization is disabled. Charge the complete WHERE work and the single SUM call visit. The admitted predicate and typed reads cannot raise an intervening SQL error. |
| `Scan`, matching row | Charge the aggregate and its column visit before adding the signed value to the running total. Visit each native live run in logical order across gaps or the dense base in increasing ordinal order. Any ordered prefix overflow or work exhaustion rejects immediately. |
| `Scan`, nonmatching row | Advance without charging an aggregate visit. Non-nullable `IS NULL` and a NULL comparison have an empty selection. `IS NOT NULL` folds the complete group. |
| `Scan`, dense base bounds prove an empty or complete selection | An empty selection produces NULL without reading cells. A complete selection uses the existing checked BIGINT summary when its prefix proof succeeds. Otherwise fold the complete dense sum span in encounter order with its existing individual charges. |
| `Scan → Done`, all matching rows folded | Return an owning single-cell result with the signed total or NULL on an empty selection. The admitted result always fits the existing result limits. Binding and zero FETCH retain the existing earlier transitions. |
| `Bound`, declined admission | Keep the ordinary group, expression, and output path including incomplete WHERE work, skipped projections and every other layout and query shape. |

The logical predicate phase precedes aggregate work because it settles all
checked WHERE work before any sum visit. The physical block scan can then
compare each cell and fold selected cells with no membership allocation or
repeated row lookup. A remaining unvisited predicate is free of checked
failures under this proof. All checked arithmetic is in the original encounter
order, with the work check ahead of the same selected addition. A rejected
aggregate releases the private result and does not change the immutable input.
For `R` rows, `B` native live runs and `H` deletion gaps, the packed scan has
`O(R + B * (1 + log(1 + H)))` worst-case work. The dense scan reads `O(R)` cells,
or uses `O(1)` work with admitted constant bounds and summary. The serial
layouts take `O(1)` auxiliary space. Eligible batches use the [parallel BIGINT
sum model](parallel-bigint-sum.md) to prove all prefixes with bounded worker
slots, then replay ordered additions if the proof cannot admit the result.
Both schedules add no retained storage or I/O. The admission checks use the
bound expression, filter and current input owner.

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
