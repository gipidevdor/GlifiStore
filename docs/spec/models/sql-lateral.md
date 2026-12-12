# LATERAL derived SELECT

Implementation-derived contract [I] for GFS-SQL-001, GFS-TX-TABLE-001 and
GFS-MODEL-001. The model was reviewed before implementation.
The [pinned Foundation grammar](../../../grammar/iso/sql-foundation-2023.bnf.xml)
defines a lateral derived table as `LATERAL table subquery`. The admitted table
subquery uses the existing SELECT grammar, a correlation name and an optional
complete column alias list. The [joined-table model](relational-joins.md)
governs column merging, qualification, projection and join cardinality.
The [V3 paged relational path](v3-paged-joins.md) applies these rules using
checked named source owners and one private result bag per active invocation.

## Owners, modes and visibility

The statement owns immutable SQL syntax. Execution pins one catalog or
transaction-private view and borrows bound parameters for the call. A prepared
SELECT owns source descriptors, capture descriptors and the state necessary to
apply its checked expressions. A capture identifies a supplying row frame,
physical slot and binding type. An active frame borrows only the immutable
row selected for the current invocation. Captured values retain the supplied
type and SQL NULL state, including NULLs from outer join extension. Owned
result cells and intermediate rows outlive their borrowed inputs only by
ordinary value ownership.

An ordinary derived SELECT binds independently. A lateral SELECT binds local
names first, then eligible outer scopes, from nearest to farthest. A matching
local qualifier hides an outer qualifier of the same name. An ambiguous local
column or a missing column under a matched local qualifier fails in that scope.
Ordinary relation aliases, merged USING columns and original qualified columns
carry the same identities into a supplying frame as into regular expressions.
Bare `*` expands the SELECT's own sources. A star qualified by a visible
outer relation expands that relation's captured columns. A dependent SELECT
returns its own projection under its correlation name and optional column
aliases.

A FROM item can supply only rows from an earlier comma operand or an ancestor
join whose left side contains that item and whose right side contains the
lateral operand. Join conditions retain their ordinary operand scope in the
outer query. The right operand of RIGHT or FULL can only use captures
independent of that join's left input. A subquery with no captures uses the
ordinary derived-table route. Sibling and nested lateral invocations carry
the actual supplying frames, preserving shadowing and the independent scope of
ordinary derived SELECTs and expression subqueries. Direct GROUP BY keys,
qualified ORDER BY keys and column keys in ranking windows resolve in the
local source scope. A projected captured value can be ordered by its result
name or alias.

## Guarded transitions

| State and event | Guard and action | Successor and outcome |
| --- | --- | --- |
| Parsed | Admit the lateral token, SELECT scope, nesting and source count. Record SQL parameters in their ordinary encounter order. | Immutable source syntax owns one lateral item and its nested SELECT. Internal captures occupy a separate typed domain from caller parameter markers. |
| Observing | A transaction starts to evaluate the statement. Visit catalog sources according to the existing FROM-first traversal, descending at each lateral source. | The pinned view and recorded dependency prefix account for sources on empty or skipped paths. Aliases and row captures add no catalog entry. |
| Describing | Bind the left schema before dependent right descriptors. Check each local or outer column, operator, parameter and projection against typed schemas. Validate aliases, join conditions and dependent RIGHT/FULL restrictions, including for empty inputs. | A checked description identifies all supplying frames and the result schema without evaluating source rows. |
| Prepared | Parent binding succeeds and an effective zero FETCH skips row execution, or a required supplying input has zero rows. | No invocation of the dependent SELECT for that input. An empty supplying LEFT input emits no extension rows. |
| Prepared or advancing | A supplying row is reached. Admit the row invocation before opening or evaluating dependent sources. | The invocation adds an active frame and reads the same snapshot with the same statement-wide work counter. |
| Invoking | Evaluate the SELECT in its own scope with the current frames, including its filters, grouping, DISTINCT, ordering and slicing. | The completed right row bag is private to the current supplying row. No invocation can see another invocation's correlated values or results. |
| Matching | Evaluate ON or the bound key comparison for each inner result in encounter order. Admit resulting cells, rows and bytes before emission. | TRUE contributes one row per pair. A preserved LEFT row with zero accepted pairs emits one NULL-extended row, including when the right bag was empty. |
| Advancing | The current supplying row's candidates were visited. | Destroy the right row bag and borrowed frame before advancing. Preserve ordered prefix and first diagnostic behavior if a later row fails. |
| Returning | Every reached invocation completed and final SELECT processing succeeded. | Publish only the owned query result to the caller. The catalog and transaction publication path have no new transition. |
| Rejecting | A syntax, binding, dependency, allocation, work, expression or result bound fails. | Return the first reached failure through the existing query result boundary. Discard the private query result and all in-flight state. The admitted read dependency prefix remains in the writing transaction. |

Capture installation and consumption are synchronous. There are no callbacks,
new workers, retries or new I/O authorities in the reference path. Abandoning
an invocation releases its frames before their input owner dies. Progress
assumes a finite catalog read and finite allowed allocations and computations.

## Bounds

Each block admits 64 sources, 16 table parentheses,
10,000 physical columns and the statement-wide bound on expression depth.
Each lateral derived operand consumes one source in its enclosing block and
starts its own bounded SELECT block. Lateral SELECT nodes count toward the
16 nested SELECTs and four nested SELECT levels. Admit the call before evaluating work proportional to a
row or opening a new dependent result. Charge every invocation to the shared
work counter, including those returning no rows. The existing per-stage and
per-result limits of 100,000 rows, one million cells and 64 MiB of typed payload
remain in force, with 10,000,000 work units for the whole statement. A
dependent right row bag can be released independently after use. Captures
borrow within each call and cannot outlive the supplying frame. With up to
`D` active SELECT blocks and `S` sources in a block, at most `D(S - 1)`
preceding operands can supply active frames. A lookup can visit this bounded
prefix. Existing expression subquery retention applies across the statement. Any cache of
materialized correlated values requires proof of equivalence across frame
identity, representations, diagnostic order, work charge, parameters and
snapshot.

While a supplying frame is active, each copy into a new owned TEXT value
charges the shared work counter in complete 64-byte units. The ordinary node
and cell visits account for shorter values. This includes a projected right
bag before the enclosing `ON` condition can discard it. Test each projected
cell's payload extent on the borrowed value before allocating a copy. Move
already owned computed cells into the result. A borrowed DISTINCT candidate
acquires cells only after its membership and result-shape guards pass. Text
work from intermediate scalar evaluation and aggregate ownership is charged
where it is incurred. In all cases a failed guard discards the private bag and
terminates the current statement at that prefix.

For `L` supplying rows reached, `R_i` inner rows visited for invocation `i`,
`K_i` candidate rows emitted by that inner SELECT, `M` joined rows emitted,
`W` physical joined slots and `B` joined payload bytes, the reference cost
includes `O(L + sum(R_i + K_i) + M W + B)`, plus preparation of the bound
descriptors and the ordinary per-invocation expression, cell read, compared
text prefix, grouping and ordering costs. Emitting the materialized rows
requires at least their `M W` slots and owned payload. An arbitrary filter
must visit the relevant candidate rows where a match or decisive failure can
depend on each one. Reads and storage I/O
include all dependent invocations of the existing table access path. Parent
frames retain admitted inputs at each nesting level, and the active right bag
has its own bounded extent. Worst cases include all-empty inner results,
fragmented or skewed storage, duplicate and all-NULL keys, and late errors.
The work cap governs nested invocations together. An uncorrelated source can
share one immutable result under the ordinary joined-table contract.

## Optimization refinement

One preparation binds the immutable syntax, schemas and parameters on the
pinned view, preserving static type and diagnostic checks for empty input.
Invocations reuse bound expressions and install fresh row frames, ranking
values and pagination state. A direct dependent derived operand lends its
completed vector of rows to the join, avoiding an extra row-block rebuild.
The prepared SELECT can also keep its first reached residual filter descriptor.
The descriptor borrows immutable syntax and call parameters, and uses checked
schema ordinals. It never substitutes captured values as constants. Select this
fallback after the ordinary materialization and runtime BIGINT admission guards.
Compile constant text patterns only on the first non-NULL subject that demands
them. A successful preparation retains its logical debit for every later
qualifying visit, with no change to diagnostic order. A skipped invocation
performs neither preparation nor row work.
For an admitted equality shape,
bounded ordered lookup can remove a scan when admission proves domain,
ordering, NULL treatment, candidate order and work accounting. Its cost
includes checked source preparation, `O(L log(R + 1))` probes on `R` rows and
per-match visit/output work, in addition to the required work of remaining
clauses. Establish the exact logical charge of skipped reference visits at
the point where they would have been reached. Use the ordinary traversal
when a comparison, projected evaluation, storage generation or accounting
obligation is unresolved. Bound the total cost of an admission attempt and
fallback.

Only contiguous fixed-width, independent loops with the same typed outcome,
output extent and diagnostic prefix are candidates for SIMD. Architecture
code belongs under `src/platform/`. A scalar route covers short inputs,
partial native vectors, NULL or mixed domains, unsupported layouts and other
targets admitted by the product. Default acceleration requires native equivalence and
paired end-to-end Release results under the project's performance rules. A
kernel observation does not establish an end-to-end benefit. Establish setup,
lookup, materialization, peak memory and fallback cost separately.

### Packed BIGINT equality mask [I]

The Apple ARM64 dispatch applies after index admissions, on an active lateral
invocation using direct BIGINT equality, one non-null packed delta column,
and no separate base input. Verify the physical width of its packed owner
before taking contiguous spans. A threshold of 16 rows leaves short scans on
the ordinary path.
The mask compares the invocation's BIGINT key against a bounded packed block.
The block produces one ordered match bit per admitted physical row. The valid
span fits one 64-bit mask, and a partial vector tail reads only the remaining
cells. Match discovery is infallible. For each match, charge the original
predicate work from the last visited row through that match before evaluating
projection. Charge the trailing miss range only if execution reaches it.
Thus a projection, work or fetch boundary can conclude the invocation before
any later logical visit. Auxiliary storage for match discovery is constant.
For `R` reached physical rows, comparison still reads `O(R)` cells when no
ordering or index fact permits skipping. SIMD reduces instructions per block
without changing the work charge. Native witnesses must include values at both
signed extremes, partial blocks, multiple matches, no matches, and errors at
both a decisive match and its remaining tail. The scalar path and the indexed
path retain their respective admissions. An independent scalar mask evaluates
each row in order and sets exactly that row's bit for equality. Compare every
mask length from zero through 64 against this oracle, including inputs whose
address is not aligned to a full vector. Capture paired observations for the
ordinary prior traversal and an otherwise identical packed-scalar control, so
boxing and block-level traversal benefits are distinguishable from SIMD.

### Reused packed key order [I]

After primary-key admission, a prepared block can verify or build a private
key order for its immutable one-column packed input. Admission requires direct
BIGINT equality, at least 256 source rows and at least 16 expected invocations,
no effective FETCH cap, and enough current work budget for a full predicate pass.
Check monotonicity on the active delta owner once. A monotone source supports
binary search directly. Otherwise sort `(key, encounter ordinal)` pairs once.
Admit the owner and extent before attempting the optional allocation. A
failed reservation leaves the order empty and every later invocation on that
owner uses the ordinary route. Check owner and row extent before every reuse. Charge
each ordinary visit prefix before projecting a matching row, then settle the
remaining miss range. Stable physical ordinals preserve duplicates and failure
order. A rejected fast-path attempt reads at most two packed passes and falls
back to the checked scan. Setup costs O(R) for monotone keys and O(R log R)
for unsorted keys, with O(1) or O(R) auxiliary storage respectively. Each probe
uses O(log R + M) key and ordinal work for M matching rows, plus ordinary
projection, output and ordering costs. Each prepared block can retain one
nonmonotone order with one pair per source row. A named packed input can
contain up to 1,000,000 rows. The 100,000-row cap applies to result bags.

Each successful indexed invocation charges three predicate steps per source
row, including its trailing misses. Let `W` be the original statement work
budget and `Rmax` the catalog table row cap. Orders with a completed first
invocation retain at most `floor(W / 3)` pairs in total. Their complete
predicate charges have already come out of the one shared budget. A first
invocation may still hold an index when its projection evaluates a nested
SELECT before charging its tail. With `A` active first invocations, those
pending orders add at most `A × Rmax` pairs. Each pending order also had
to fit a full predicate pass in the available budget at its own admission.
The number of orders is at most the 16 nested SELECT occurrences and
`A` is bounded by the active nested SELECT depth. These bounds cover
both retained and in-flight setup space independently of the result bag
limits. A runtime rejection drops all prepared orders with the statement.
Benchmarks must separate lookup reuse, setup, scalar or SIMD scan fallback
and admission controls.

Check lateral scopes, shadowing, ON rejection and LEFT NULL extension,
RIGHT/FULL restrictions, ordinal parameters and outer NULL typing. Include
empty and bounded inputs, nested and chained dependencies, duplicate keys,
per-row grouping/pagination, first-error and work boundaries, and a writer
conflicting with a syntactically observed inner source. Native oracles compare
the admitted fast path with the general execution shape. The [native
campaign](../../../engineering/evidence/native-lateral-local-2026-12-05/README.md)
records separate matched Release observations for key lookup, packed scalar
and NEON paths, including setup and fallback controls.
