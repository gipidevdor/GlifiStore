# Joined tables and derived sources

Design review for GFS-SQL-001, GFS-TX-TABLE-001 and GFS-MODEL-001. The
[pinned SQL/Foundation grammar](../../../grammar/iso/sql-foundation-2023.bnf.xml)
defines `table reference list`, `parenthesized joined table`, `cross join`,
`qualified join`, `natural join`, `named columns join` and `derived table`.
The supported forms and scope transitions below are implementation-derived [I].
The [LATERAL model](sql-lateral.md) extends the states with captures and dependent
invocations. Optional partitioned joins and other table-primary forms such as
UNNEST and JSON_TABLE remain open, along with SQL:2023 Core qualification.

## State and transitions

The initial state is an admitted SELECT parsed from untrusted SQL. A read owns
one pinned immutable catalog or transaction-private view. The syntax owner
retains each FROM table-reference tree and the nested SELECTs it names. Each
query block resolves its own FROM scope against the same snapshot and bound
parameter sequence. Modes are INNER, LEFT, RIGHT, FULL and CROSS. Qualified
joins use an ON predicate or a USING list. NATURAL derives its list from both
operands. A comma in FROM denotes a product of complete table references.

A contextual `ON` or `USING (… )` starts a condition only when a qualified
join is awaiting its suffix. Propagate that state through an unparenthesized
right operand, including a CROSS or NATURAL factor inside it. A comma or
table parenthesis starts a fresh table reference. In other positions these
names can be implicit aliases under the ordinary identifier rules. Explicit
or quoted aliases resolve before testing for a trailing condition.

| From | Guard and action | Outcome |
| --- | --- | --- |
| Parse | Read a named table, a parenthesized joined table, or a parenthesized SELECT with a correlation name. Charge each named or derived leaf against the current block's 64-source bound before parsing the leaf or allocating its names. Aliases count separately even when they name one catalog table. Parentheses group existing leaves and a derived SELECT starts its own block. An explicit join takes precedence over a comma. Parentheses and pending ON/USING clauses determine nested operand boundaries. | A checked tree owns ordered operands, conditions and aliases. A 65th leaf returns `limit` before binding or evaluating any source. An ON/USING-free CROSS or NATURAL join forms immediately. An explicit USING list is nonempty and contains only column names. A list alias is introduced by AS. |
| Observe | A transaction starts to evaluate the statement. Visit the FROM tree left operand first. A derived operand visits its own SELECT at that position. Then visit each expression SELECT in parser encounter order, including expressions that may be skipped. | Register each base table name against the current transaction view under the existing dependency cap and prefix contract. A derived correlation name never supplies a catalog key. |
| Describe | Bind children before their parent, even for empty inputs. Resolve a named table against the catalog and a derived SELECT in its own scope. Apply an optional derived column list of exactly the input width and distinct names. Resolve each ON against the two immediate operands and check Boolean or unknown type. | A private descriptor maps visible output and relation-qualified names to typed input ordinals. Describe obtains derived labels and types without evaluating rows. Subsequent SELECT clauses bind to the completed FROM descriptor before pair evaluation. |
| Prepare named keys | In USING order, resolve each key to exactly one visible column on each side and validate equality domains. For NATURAL, take the common visible names in left schema order. Repeated USING names, a missing USING name or an ambiguous common name fail during description. | The join has ordered pairs of typed equality keys. A NATURAL join with no common names uses TRUE for each candidate pair and retains the NULL extension of its join mode. |
| Materialize | Evaluate each required source against the pinned view. Build joins in operand order using the already bound descriptors. Evaluate an independent derived SELECT once per traversal of its operand tree under the statement work and result bounds. An effective zero FETCH skips this transition after complete binding. | Match only TRUE. Emit each matching pair including duplicates. Extend an unmatched preserved left row with right NULLs, then emit unmatched preserved right rows in right encounter order with left NULLs after processing the left input. Either input may be empty. |
| Return | All checks and final SELECT evaluation succeed. | Deliver owned rows and result labels. An explicit ORDER BY governs final delivery order. |
| Any | A syntax, binding, dependency, expression, allocation, checked size or work guard fails. | Return the first reached failure at the statement boundary, release private plans and rows, and preserve catalog state and earlier successful transaction operations. A writing transaction keeps its admitted read dependency prefix. |

See the [subquery model](sql-subqueries.md) for shared nested SELECT admission
and [read dependency ADR](../../adr/0041-relational-read-dependencies.md) for
snapshot authority. A failure during observation preserves that ADR's prefix
state. Joins do not write tables, publish a catalog or retry. Completion assumes
finite allocation, input row reads and nested SELECT execution paths. The
[paged named JOIN executor](v3-paged-joins.md) uses checked persistent reads
and statement-private scratch under the same plan and evaluation contract.

## Visible columns and matching

An ordinary ON or CROSS result presents visible left columns followed by
visible right columns. USING and NATURAL present merged key columns first in
key order, then the remaining left and right columns in operand column order.
A bare column and `*` use this visible schema. An exposed
operand qualifier and `qualifier.*` still refer to that operand's own column
names and values, including the original keys, with NULLs when that operand
is absent. The optional alias in `USING (...) AS alias` qualifies only the
merged keys. A catalog-table alias hides the original table spelling. A
derived SELECT exposes its own alias, labels and values. Its inner names do not
qualify outer references. Parentheses alone retain the enclosed qualification.
Duplicate qualifiers in the same scope and any column reference with multiple
matches fail. GROUP BY identity and qualified ORDER BY use resolved
ordinals under the existing grouping and ordering contracts.

Each named-key condition compares the original operand values through ordinary
typed equality. A NULL in any key cannot yield a match. A merged key takes the
left value for INNER and LEFT, the right value for RIGHT, and the first non-NULL
value for FULL. Equal-domain values preserve their scalar representation.
A BIGINT and DOUBLE pair compares without pre-rounding the BIGINT and exposes
a DOUBLE merged key. DECIMAL comparisons still require DECIMAL operands. An
untyped NULL from a derived result is compatible with the
opposite typed domain. Neither merging nor name resolution removes the source
slots needed for qualified reads. Descriptors have no physical uniqueness
claims and conservatively account for null extension. The ordinary SELECT
binding and evaluation paths continue to control projection, filters,
grouping, windows, ordering and pagination.

## Resource bounds and refinement

Admit at most 64 operand sources and 16 levels of table parentheses per SELECT
block. Retain the statement's token and expression bounds and its limit of
16 nested SELECTs and four nested SELECT levels. Each block with `S` sources
has at most `2S - 1` relation nodes. The parser saves a pending qualified join
only after admitting its left operand. It parses the right operand before
reading the saved join's condition, then restores the caller's contextual
condition state. Pending joins use `O(S)` private slots per block, shared
across that block's active parenthesis levels because each slot follows a
distinct leaf. A guard checks table parentheses before descending. With
`D <= 5` active SELECT blocks and `P <= 16` table parentheses per block,
table-reference parsing adds `O(D(P + 1))` call frames to the existing
expression frames. Binding, observation, materialization and destruction
follow the checked tree with `O(DS)` relation call frames. Private widths,
including hidden source slots and merged keys, are checked against 10,000
columns. A materialized
join stage admits 100,000 rows, one million cells and 64 MiB of typed payload.
Live prepared FROM plans share a 64 MiB byte allowance for their owned
projection labels and rewritten aliases. Debit name bytes before copying them,
keep one result-label owner, and release the allowance with its plan. The
ordinary SQL input and projection width limits bound temporary syntax and
per-name metadata. Exhaustion during binding returns a limit error before row
evaluation. Check extents and products
before allocation or traversal when applicable. For a known cartesian product,
including a no-key NATURAL join, check the exact output extent before
enumeration. If TEXT may be replicated, account for replicated byte extents
before copying. All stages charge the statement work counter for comparisons,
key evaluation, copied output cells and the downstream SELECT. A derived SELECT
uses the same work counter, parameters and catalog lifetime. A prepared FROM
plan retains the derived SELECT's bound result and expression metadata, and the
ordinary per-result limits govern its owned rows. Each operand tree traversal
evaluates its independent derived values once. A dependent ancestor can replay
a subtree containing an independent sibling. Each replay charges its ordinary
work and releases its rows, with no row cache between supplying frames.
LATERAL adds the supplying row to the prepared invocation. Joins materialize operands and stages before
final filters and pagination, including when a small final result would fit on
its own.

### Scoped SELECT preparation

After the FROM descriptor is complete, build a private scoped SELECT from
the borrowed syntax. Keep pagination, the set quantifier and the nested
SELECT owners. Resolve each projection in written order, expanding a
wildcard in the applicable schema order. Copy an explicit alias or direct
column name only when making the retained binding name and result label.
Check projection width and debit both owned spellings before copying them.
Resolve the filter, group filter, grouping keys and sort keys in their
existing order. Each qualified grouping or sort key supplies its resolved
ordinal name directly. The old qualification and unresolved spelling remain
in the syntax owner. Finish by binding the resulting expressions and clauses
against the same snapshot and call parameters.

The private SELECT owns its rewritten fields and shares only unchanged
expression and subquery owners. Keep the cached syntax unchanged, including
on rejection. The stored expressions, aliases, labels and sort descriptors
correspond to the previous copy-and-rewrite sequence. Name and work bounds,
diagnostic order and observable evaluation stay the same. Allocation can
fail at a different point because the discarded copies are absent. For `P`
written projections, `E` expanded projections, `G` grouping keys and `K`
sort keys, private descriptor storage uses `O(P + E + G + K)` slots and
the bytes of the admitted spellings. Scope lookup and expression rewriting
retain their existing costs. There are no extra row visits, workers or I/O.
Verify mixed wildcard and scalar projections, explicit and derived labels,
qualified keys, grouped filters, pagination, repeat preparation and the first
failed scope lookup in competing-error cases.

### Packed BIGINT intermediates

After binding both operands and extending nullable slots for the join mode,
choose packed row blocks when every physical output slot is `BIGINT NOT NULL`.
This covers eligible ordinary INNER and CROSS stages. A slot synthesized for
type widening or FULL key coalescing is nullable in the private schema. A
derived SELECT retains a nonnull BIGINT fact only for a completely bound,
direct projection of a nonnullable BIGINT column outside grouping,
aggregation, ranking and existence evaluation. Outer extension is already accounted
for in the supplying bound schema. Expression outputs and other derived
slots retain the conservative nullable description. A stage with any
nullable or other typed slot retains `Value` blocks. The selected empty
layout survives clearing between invocations of the bound stage.

Each accepted pair still checks the row/cell limit and charges one unit per
output slot before acquiring its destination. In the packed mode both source
ordinals are live, every output is an original BIGINT slot, and there is no
null extension or synthesized slot. Chargeable result bytes are exactly nine
per slot. The admitted cell limit proves that every prefix fits 64 MiB. Nine
bytes contribute no additional full-64-byte units, so those per-cell checks
and zero charges can be omitted. Other join checks and pair ordering still
run at their original positions. Copy contiguous signed cells from a packed
delta and use the admitted typed cells on the other layouts. All borrows end
before their operand owner is released. The successor owns the copied cells,
and downstream SELECTs and joins use their existing typed input view.

With `M` accepted rows and `C` slots, emission still needs `O(MC)` cell
work. Its occupied payload uses `8MC` bytes, plus block rounding and directory
metadata. No extra traversal, alignment precondition, allocation on failed
shape admission, or worker is needed. The layout does not alter predicate
evaluation, input ownership, sorting, matching, or I/O. Check rejection at
the original width and work bounds, duplicates, qualified and merged keys,
chained stages, nullable fallback and a retained consolidated base. Measure
with owning output kept small so the intermediate layout cost is visible.

Indexed file-backed private operands with that complete nonnull BIGINT
binding and admitted fixed inline row width use the same native cells under
the [operator memory authority](operator-memory-authority.md). An accepted
pair transfers the original left and right row lanes in order after the
ordinary row limit and complete per-slot debit. The transfer needs one
bounded reusable row scratch; only the private receiving owner is changed.
Resident and paged native rows preserve the complete column shape, including
qualified duplicate slots. Derived range replay uses the same packed carrier
only after settling its admitted predicate and projected-cell debit. The
generic projection, emitted pair and spill paths remain available for other
bindings, unqualified layouts, and exhausted optional credit. This is a
physical representation choice for the existing match schedule. Neither
reassociation nor predicate movement is authorized by the derived-column fact.

### Pinned base proofs and operand ownership

The root query records whether it borrowed a published ordinary file catalog.
A prepared SELECT can use this proof only when its input is a named table
borrowed from that catalog. A derived result or joined intermediate owns
private rows and lacks the proof. A transaction working view also lacks it.
The ordinary primary-key helper still verifies that the active table has the
required key column and a suitable layout before seeking a range. This bounds
the ordered range work of each eligible derived scan without removing any
subquery binding, dependency observation or logical scan charge.

Joined SELECT resolution returns the private rewritten syntax and its visible
labels together. The projection-label lease still admits each alias and label
before ownership is transferred. If resolution rejects, discard the private
syntax and labels. A named-row operand borrows through a reference to a live
table lvalue in the retained catalog.

When a parent join requests an operand, evaluate that operand at its usual
position. One scoped operand holds exactly one of three representations.

| State and guard | Transition and outcome |
| --- | --- |
| `Named`, input belongs to the pinned or transaction-private catalog | Borrow its base and delta. Closing the operand releases only that borrow. |
| `Evaluated`, a derived SELECT returns at most 64 rows, or it is the active dependent right operand | Transfer the owning result vector into the operand. The caller borrows its ordered rows without copying the cells. Closing it destroys the owned vector. |
| `Materializing`, a larger independent derived operand or a child join supplies rows | Lease the plan's initially empty private delta before preparing it. If preparation fails, retire the partial delta during unwinding. Otherwise closing the lease clears it after all uses end. |
| `Borrowed`, matching or callback work is ongoing | Only a live operand lvalue can issue a view. A left operand outlives every dependent right invocation. Each right operand closes before the next invocation and before its supplying correlation frame ends. |
| `Borrowed` or `Materialized`, projection completes or evaluation unwinds | Release each private delta through its lease. A SELECT that directly consumes a private relation retains its lease across the enclosing SELECT evaluation. |

Bind every operand before evaluation and keep the same row
count, encounter order, key ordering, value types, NULL handling and logical
work. The short route removes a second row and cell traversal and the
transient delta allocation. It borrows `O(MC)` already emitted values for `M`
rows and `C` columns with `O(1)` new owner state and no new I/O or participants.
The larger independent case retains its existing `O(MC)` migration and delta storage.
The proof applies to the actual catalog owner and generation. Verify paired
joins across sparse and dense keys, empty and larger operands, projection
failures and limits, repeated dependent frames with a privately materialized
right join, and a private key change with an earlier snapshot pinned.

### Cardinality-only terminal JOIN

After binding, a terminal, non-dependent packed JOIN may serve one plain
`COUNT(*)` without retaining the joined rows. The SELECT has no filter,
grouping, HAVING, DISTINCT, ordering, ranking or existence-only projection.
Its operands retain the ordinary source lifetimes, and every child stage runs
its own ordinary schedule. After the usual zero-FETCH guard, the root matches
pairs in the existing order, using the same input and row/cell limits. Its
private sink charges one unit per joined cell and advances an admitted count
instead of allocating that row's cells. The packed layout proves the existing
byte limit and extra per-cell work checks cannot reject.

A root with no keys or condition has an exact Cartesian extent. Check the
product against the same row/cell limit before forming it; zero operands admit
an empty product. The bound also admits multiplication by the physical width.
The reference always debits one step for each left row, including those with
no possible partner, and one per joined cell. Settle both debits before
returning the checked cardinality. There are no intervening predicate calls
or other checked failures on this route. Work exhaustion retains the same
diagnostic and discards the private count and remaining work budget.

Only the existing COUNT aggregate consumes the root count, including zero,
with its normal work charge, result labels and offset/fetch behavior. It never
borrows a joined slot. The optional count belongs to one synchronous prepared
invocation and does not change the child plans or leak to other reads. For keyed
and arbitrary ON joins, matching and comparison costs remain as below but the
root adds only `O(1)` output scratch and no `O(MC)` cell retention. For the
unconditional root, emission and logical charging use `O(1)` time and scratch
after obtaining child extents. Both modes retain the ordinary input, sorting,
error and I/O costs. Check duplicates, empty operands, nested stages, work/cell
rejection order, arbitrary ON errors, and pagination. Compare with a materialized
reference and keep nullable or mixed shapes on the existing schedule.

### Single BIGINT equality key

An independent indexed join with one equality key and BIGINT on both
bound inputs can retain each present signed right key at its source
ordinal. Admit this after the existing right visit charge and ordinary
ordinal index allocation, for right inputs larger than one delta block.
The existing parallel terminal count probes retain their ordinary index.
Allocate at most one signed word per admitted right row. If that optional
allocation fails, continue through the ordinary index builder with its
original remaining work and before examining any key.

Read each right value in its ordinary sequence and include exactly the
same non-NULL ordinals. Sort those ordinals with the same native sort,
signed key order and ordinal tie break. Read each left key once after
the ordinary left visit charge. NULL skips probing. Pass a present
signed key to the same binary lower bound and ordered matching walk.
Each compared pair charges one unit in its usual place. BIGINT comparison
is total, requires no text charge and agrees with the existing typed
relation for every signed value. The ordinary pair emitter still owns
row, cell and work checks, match flags and outer row order. Independent
subtrees are evaluated before this selection, and dependent invocation
and other key domains keep their existing comparison.

This removes repeated row address resolution and variant dispatch from
sort and probe comparisons. With `L` left rows, `R` right rows and `M`
matching pairs, read at most `L + R` typed input keys. The ordinal sort
and matching walk retain the ordinary comparison bound and charge
sequence. Auxiliary scratch grows by at most `8R` bytes, capped at
eight million bytes by input admission. Emission, downstream SELECT
work and I/O retain their existing bounds. The speculative allocation
has no row or budget effect on fallback. Verify signed endpoints,
NULL exclusion, duplicate order, outer retention, exact first work
and row-limit errors, and short-input control against the scalar route.
[Native signed-key measurements](../../../engineering/evidence/native-v3-cross-paths-local-2026-12-12/README.md#join-indipendente-su-una-chiave-bigint)
cover the first admitted size and larger one-participant joins.

### Bounded typed BIGINT key tuples

An independent indexed JOIN can retain a complete right equality tuple
rather than repeatedly acquiring its source values. This refines the same
ordered equality operator established for USING and NATURAL. Use its already
bound key descriptor order, with two through eight keys, and require the
exact BIGINT domain on both sides of every key. Nullability is allowed. No
coercion or derived comparison domain is inferred from sampled data. A tuple
of present signed coordinates is ordered lexicographically by ordinary
signed comparison and has exactly the same identity and equivalence as its
complete source key. A missing component excludes the row from the matching
index. The ordinary outer preservation owner still retains that ordinal.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Ordinary right visit charge and index allocation completed, fixed integer keys, nonempty operands | Admit either an inline owner of at most one delta block of right tuples with enough left probes to amortize capture, or a checked private typed page owner for an already promoted right source. Bound key count and input-cell extent before acquiring it. | Empty optional key cache or the ordinary index builder, with no additional SQL debit and no source-key read on decline. |
| Visit a right source ordinal | Read the original key components in binding order, charging one unit before every reached component after the first. Stop at the first NULL, as in the ordinary completeness test. Append the complete signed tuple at the exact source ordinal before admitting it to the ordinary permutation. | The same ordinal inclusion, NULL extension authority and first reached source/work failure. |
| Order completed right permutation | Resolve each compared tuple from the immutable cache. For every reached lexicographic component, charge one ordinary comparison unit and compare signed values. On equality keep the existing ascending source ordinal tie break. | The same native comparator result and actual comparison sequence, with the ordinary row limit and remaining work unchanged. |
| Visit left ordinal | Settle the ordinary one-unit left visit, capture its complete key through the same component and NULL checks, then use the existing lower bound and matching-run walk over the right ordinal permutation. | Every admitted match, in original right-ordinal order for a complete equal tuple, under the same emitter, preservation flags and first SQL diagnostic. |
| Reject or retire | Release the typed cache and its private page owner after the permutation and every consuming call leave. | No cached data, ordinal, or partial result crosses the stage boundary. |

A checked private page owner retains one signed cell per admitted right
coordinate, with the cell count at most the ordinary source cell limit.
The row coordinate is its checked ordinal multiplied by the fixed key
width. Each reached read or append resolves the complete tuple using the
[fixed-width typed spans](v3-paged-joins.md#fixed-width-typed-source-batches)
without a per-row tag or frame. Physical scratch acquisition can decline
before the first capture; physical transfer failure after capture begins
aborts the private stage, retaining ordinary SQL work ordering. A left or
right key source is already checked by the ordinary source owner. No earlier
persistent source read may be skipped. Both ordinary and cached strategies
use the same native sorting and binary search implementation without assuming
its comparison count, preserving comparator return order for all keys and
library versions. The existing native qualification on paged permutations
still applies independently. Mixed numeric, text, other domains, wider
keys, dependent invocations and shapes that do not justify capture continue
to use the ordinary comparator.

For L left rows, R right rows, K <= 8 keys and J emitted pairs, the existing
lower bound is Omega(L+R+J) visits. The capture reads at most O((L+R)K) source
values. Sort and search use O(KR log(R+1)+KL log(R+1)+KJ) comparisons in the
same ordinary work contract, with O(RK) retained cells and bounded resident
page windows for the promoted-source case. The inline owner uses at most
one delta block of fixed-size tuples, independent of input size. A cache
access decodes at most K cells and faults at most two pages for a reached
tuple. An allocation decline adds constant bounded admission before fallback.
Every candidate, nullable, empty, maximum extent, skewed and duplicate shape
remains subject to the same statement work and intermediate row/cell limits.
No hash collision or partition overflow is introduced. Verify signed
extrema, duplicate key tuples, NULL at each key position, outer extension,
repeated qualified USING/NATURAL projections, empty sources, unsupported
mixed domains, result/work boundary competition and page eviction above
the fixed windows. Native comparison must include a below-threshold control,
short repeated right tuples and a large selective compound relation, with
identical input, result order, complete work outcome, latency and peak RSS.

### Resident admission for a paged equality matcher

The existing page-backed right permutation and signed key cache may each
use a complete exact-sized native array acquired through the
[statement resident authority](operator-memory-authority.md#bounded-resident-right-join-scratch).
Admission is considered only for arrays which would otherwise use private
pages. The ordinary right visit charge, key admission, comparison semantics,
NULL policy and first-error order remain the same. Use the already reviewed
qualified arithmetic ordinal sort carrier, whether its callbacks load and
store a reached ordinal in a resident array or its checked scratch pages.
When keys are cached, each reached signed component uses the same typed
comparator and unit charge. Cache the original ordinal without compaction;
only fully present right keys enter the permutation. Initial ordinal order,
tie break, lower-bound midpoint sequence, right match walk and preserved
left/right emission remain identical. Do not select the resident repeat-run
optimization merely because a previously paged key carrier now resides in
memory. It retains its original independent admission.

| State | Guard and action | Outcome |
| --- | --- | --- |
| Admit permutation | At the existing qualified paged-allocation boundary, request exact bytes for the full input ordinal extent. | Empty resident ordinal owner or ordinary checked pages, both using the same sort carrier. |
| Admit signed keys | At the existing single or compound page-cache boundary, request exact signed cell bytes for the checked original right ordinal and key width. | Empty resident key owner or ordinary page cache. Unsupported shapes still use the ordinary comparator. |
| Collect, order and probe | Visit the same original operands, charge at their ordinary positions and access only initialized right ordinals. | Exact matching order, work, diagnostic prefix and result ownership. |
| Retire | Release allocations and their shared statement credit after matching. | Same private stage outcome and no borrowed state or data retained across calls. |

The comparison/sort class remains `O(KR log(R+1)+KL log(R+1)+KJ)` for `L`
left rows, `R` right rows, `K` key components and `J` emitted pairs. Resident
scratch is linear in admitted `R × K` or `R` under the exact shared byte cap;
resident coordinate access needs constant work and key reads need at most
`O(K)` copy work. Spilled arrays retain the existing bounded page windows and
checked I/O. There is no preliminary key scan or replay. A rejected optional
allocation adds constant admission work and at most one bounded attempted
allocation per array. Check the same comparison trace and exact SQL boundary
for the array and paged carrier, including admitted and denied credit.

### Total compound ON predicate planning

An independent INNER JOIN can choose the indexed tuple algorithm for an
ordinary ON predicate containing only an AND tree of two through eight
opposite-side column equalities. Complete binding precedes this optional
recognition. Require the established packed nonnullable BIGINT output
shape and no correlated captures or dependent operand. Reject any other
expression or type, including constants, computations, nullable columns
and mixed numeric domains. The existing ON contract evaluates both operands
of every binary AND eagerly. Each checked equality reaches exactly its
binary node and two borrowed column leaves, charges three work units, and
compares two total signed BIGINT values without text debit. Every AND node
charges one additional unit. For K equalities the complete ordinary debit
per candidate is therefore exactly 4K-1, independent of equality outcomes
and tree association. The ordinary outer row visit still charges one unit.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Completed independent sources, bound total conjunction, both extents within the bounded preview range | Compare the candidate product to a conservative estimated sorting and probing cost. Check the complete ordinary candidate debit and original left visits against remaining work using checked division before allocation or traversal. | The ordinary route or an uncharged bounded typed preview. A failed bound does not itself produce a work diagnostic. |
| Preview admitted | Capture complete signed right tuples in checked source ordinal order and sort their ordinal permutation lexicographically with ascending ordinal ties. Capture each complete left tuple in encounter order and locate its equal range through binary bounds. Retain the match interval and exact cardinality, stopping before either the ordinary result-row limit or remaining emitted-cell work can be exceeded. | Exact pair sequence and complete logical work witness, or ordinary fallback with all work and output untouched. |
| Preview complete, every predicate and emitted-width charge fits the original remaining work and all matches fit the original intermediate limits | Settle the complete original candidate and left-visit debit. Emit each retained equal range in left encounter and right ordinal order through the ordinary pair emitter. | The same accepted pairs, same final work counter and completed ordinary output. No intervening SQL work, row, cell, payload or expression guard can fail. The downstream SELECT has not begun. |
| Speculative acquisition, checked private key access, incomplete shape, limit proof or physical preview fails before settlement | Release provisional tuple, interval and permutation owners. | Execute the ordinary nested predicate against the same immutable input and original remaining work so the first reached logical or physical failure retains its normal authority. |
| Emission or downstream failure | Retire the statement-private owners under the usual outcome. | No published prefix. |

Use a bounded resident preview for at most 1,024 right and 4,096 left rows,
with at least 32 on either side. Its cost policy requires the candidate
product to be at least four times the estimated (L+R) log2(R+1) index
comparison scale; the estimate supplies no authority over SQL admission.
The ordinary route handles smaller shapes and larger extents. Tuple
capture is uncharged physical work only under this total-predicate proof.
For W fixed nonnullable BIGINT output columns, the exact emitted work is
JW, and row/cell limits guarantee the typed payload fits within the existing
64 MiB intermediate allowance. The checked combined proof allows charging
all predicate work before the emitters without changing any first SQL
failure, because no SQL failure remains in this stage. Competing row and
work errors, excess extents and all unsupported shapes decline. Matching
right ordinals are in increasing order for an equal tuple, which is exactly
the ordinary nested candidate order for that left row. Since the operator
is INNER, no unmatched extension is suppressed.

For admitted L and R, K <= 8 and J emitted pairs, the preview does
O((L+R)K + KR log(R+1) + KL log(R+1)) checked source/key operations,
and emits O(JW) cells. It owns O(RK+R+L) bounded native metadata; the right
tuple owner is retired before emission. No large, unbounded resident hash
or sort state is introduced. A declined preview adds at most the same
bounded work and storage before the ordinary nested traversal. The ordinary
work and output budgets still cap the fallback, including skew and duplicates.
Verify pure ON against its ordinary conjunction with an extra TRUE operand
for exact pair order, both association orders, signed extremes, skew, empty
and short controls, nullable/fallible rejection, and exact work boundary
and competing row/work failures against an independent eager-node oracle.
Measure the qualified selective and skewed bounded shapes separately from
the ordinary fallback and protected workload comparisons.

### Optional disjoint range evidence

Use the [guarded skew proof](execution-algebra.md#recover-disjoint-equality-windows-under-skew-i-opt-in)
only on an opted-in statement. It refines the fallback after the original
candidate bound declines, under the same complete work authority.
The privately held extrema have no lifetime outside the current stage.
The ordinary comparator, residual and emitter settle every surviving pair
in original right ordinal order. Keep the documented SQL failure prefix
when width, budget, identity, extent or private scratch admission declines.

### Repeated signed match runs

The same signed equality strategy can admit a short right input on the
qualified native comparison implementation. Require at most one delta
block of right rows (64), at least 64 left rows and at least sixteen
left probes per right row, with the original nonparallel match route.
Retain the checked signed right keys in a fixed inline array and keep
the ordinary right ordinal sort. The sorted ordinals and their typed
keys remain immutable through the match loop.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Complete signed sorting | Initialize sixteen private direct-mapped lookup slots. | No match-run witness is initially present. |
| Reach a left row | Charge its ordinary visit and read its checked signed key. NULL skips probing. | A present key selects one slot by its unsigned bit pattern modulo sixteen. |
| Slot miss | Run the ordinary lower bound and matching walk, charging each comparison and pair at its original point. Record the actual lower-bound debit and the accepted ordinal interval only after the whole walk succeeds, including the final unequal comparison if one was reached. | One reusable witness for that exact key against the unchanged right permutation. |
| Slot hit | Debit the witnessed lower-bound work before the first matching pair. For every ordinal in the witnessed interval, charge its one equality comparison immediately before the common pair emitter. Charge the trailing unequal comparison if the interval ends before the permutation ends. | Identical right ordinal sequence, row/cell limit precedence, work exhaustion and outer match flags. |
| Retire or reject | Release the private slots with the right keys and permutation. | No cached match or error crosses the stage boundary. |

Equal signed keys have identical comparison results against every right
key. The witness stores offsets into the one completed permutation and
never stores a borrowed input cell. A miss can represent an empty interval
before the first unequal candidate or at the end. Only a completed match
certifies its search debit; a rejected work charge or pair is never
reusable. The common emitter still performs the row guard, output-width
debit, payload checks and matched-right accounting in its ordinary order.
The lower-bound debit can be settled together since no pair admission
occurs between its comparisons. A cache hit retains the per-pair
comparison boundary, including the trailing mismatch after emitted pairs.

For L left rows, R right rows under the inline cap and M accepted pairs,
right-key acquisition and sorting retain O(R) reads and O(R log(R+1))
comparison work. A successful repeated lookup takes O(1) physical
search work plus the demanded matching pairs. The worst-case matching
bound remains O(L log(R+1) + M), including collisions, unique keys, skew,
empty input and misses. Logical comparison work is unchanged. The fixed
right array and sixteen witnesses add constant scratch space; allocation
of the original ordinal permutation and all output owners remain under
their ordinary bounds. Short, unqualified, wider-right and parallel
terminal-count inputs retain the original dispatch. Verify signed
endpoints, repeated absent and present keys, slot collisions, NULL and
outer duplicates, exact comparison-budget rejection and the first output
limit error against the ordinary matcher.

### Resident signed run lookup

The same single signed equality matcher can bind an inline right-key
array for independent joins with at most 64 right rows, at least sixteen
left rows and at least two left rows per right row on the qualified
comparison implementation. This also admits short stages of a relational
FROM tree. Right keys remain checked in encounter order and the original
right ordinal sort remains charged, including every comparison and its
ordinary exhaustion outcome.

After an ordinary successful sort with resident signed right keys and a
resident ordinal permutation, the common run matcher can construct a dense
lookup witness. Both owners are immutable until the join stage finishes.
The signed minimum and maximum determine the span through unsigned
subtraction of their bit patterns in the monotone signed order. Admit at
most 4096 slots, at most four slots per present right ordinal, and at least
four left probes per slot. The first 64 slots fit inline. A larger table
uses optional bounded storage; allocation decline leaves the existing
matcher and its original work. No lookup slot borrows an operand cell.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Complete admitted ordinal sort | Inspect already checked resident signed endpoints. Admit the bounded span before allocating slots. | A checked dense coordinate system or the ordinary match route. |
| Prepare private runs | For each integer in the span, observe the same qualified native lower bound through an uncharged comparator over the immutable sorted keys. Find the end of the equal run and record both ordinal coordinates and the observed lower-bound comparison count. Record empty endpoint runs for all keys strictly outside the span. | Exact witness for every possible signed probe, including absent keys, duplicates and extreme signed values. No source or scratch read, SQL debit, pair emission or delayed error. |
| Reach a left probe | Charge its original visit and obtain the checked key. NULL skips lookup. Compare the signed key to the endpoints before deriving its dense unsigned offset. | Same accepted ordinal interval, or an ordinary lookup after declined preparation. |
| Replay a run | Debit the original lower-bound comparisons, then one equality comparison immediately before each ordinary pair admission, and one trailing mismatch if the run ends before the permutation. | Original sequence of pair and NULL-extension admissions, work exhaustion and first SQL failure. |
| Retire | Release the table with the sorted permutation. | No cache crosses a stage or snapshot boundary. |

The native lower-bound count depends on the admitted signed probe and the
unchanged permutation. Equal-key run endpoints are monotone in that
permutation. For probes below the minimum, every less-than comparison is
false, just as for the minimum; for probes above the maximum every
comparison is true. These witnesses can settle the lower-bound debit in
one operation since no other checked SQL action occurs during that search.
Emission and the trailing mismatch remain separate checked steps. The
operator uses the existing sparse recent-run witness on qualifying skewed
inputs when the dense span declines. Other typed keys, unqualified
comparison libraries, physical paged key vectors and parallel terminal
counts retain their original routes. All key acquisition, sort, result
and outer-preservation contracts remain authoritative.

For L left rows, R right keys, M matching pairs and admitted span S <= 4R,
the additional preparation takes O(S log(R+1)) resident comparisons and
O(S) slots bounded independently of the table limit. Successful matching
takes O(L+M) after the original O(R log(R+1)) sort. Acquisition remains
O(L+R) key reads. The combined bound is O(R log(R+1)+L+M) plus the original
output payload work and its storage. Sparse ranges and declined allocation
have the ordinary logarithmic matching bound. No dense index is retained
in the catalog or incrementally maintained. Verify dense and sparse keys,
NULLs, duplicate order, gaps, signed endpoints, all outer modes, chained
stages, row-bound and work/error precedence against ordinary execution.

### Parallel packed key cardinality

The bound packed terminal COUNT qualifies when the independent join has
exactly one signed BIGINT equality key, a nonempty right index, and a left
extent that meets the configured SELECT scan threshold. The pinned or
statement-private operands outlive the synchronous batch. Both key cells
are present by the packed schema and the existing sorted right ordinal
owner becomes immutable after its ordinary, charged sort.

| State and guard | Transition and outcome |
| --- | --- |
| `Indexed`, eligible scan with spare participants | Attempt a bounded batch through the SELECT scan executor. Give each task a disjoint left interval and its own subtotal slot. |
| `Probing`, a left ordinal is available | Use the same binary lower bound and count its comparisons locally. Find the end of the equal run, using constant lookahead for a short run or a logarithmic upper bound. Settle the virtual one-unit left visit, one comparison per equal pair plus the ordinary terminal mismatch when present, and one unit per emitted cell. A task may stop when its subtotal would exceed the original row or work cap. |
| `Joined`, every subtotal is available and the sum fits both original limits | Debit the complete logical work and return the exact cardinality on the caller. The predicate, lookup and count operations are total, so a successful combined check proves that no intervening comparator, row or work guard can fail. |
| `Indexed` or `Joined`, unavailable batch or incomplete/over-budget total | Keep the count and post-sort work unchanged and replay the existing scalar left traversal. It owns the diagnostic when row and work limits compete. |

No callback allocates, evaluates arbitrary SQL, touches the shared budget or
publishes a row. The comparator and logical lower bound use the same search
implementation and key order as the scalar route. There is no output row
buffer. For `L` left rows, `R` right rows and `P` task slots with `P <= 64`,
the additional probe work is `O(L log(R + 1))` and its scratch is `O(P)`.
Each task and the caller check subtotals before adding, including skewed
inputs. A failed attempt can add one bounded search of each admitted left
ordinal before scalar replay. No new retained state or I/O is introduced.
Check one and multiple participants, empty and missing keys, short and long
duplicate runs, signed endpoints, mixed operands, and independent work and
row-limit failures. Measure native end-to-end cardinality against the
ordinary implementation and retain a short one-participant control.

For dimensions L and R input rows, K key pairs, M emitted rows, C physical
output slots and B emitted payload bytes, an arbitrary condition can require
L times R evaluations plus its expression and compared-text costs. A bound
opposite-side column equality uses sorted right ordinals, stable by ordinal
within a tie, and binary search. A lexicographic K-key route can use the same
index. It needs O((R + L) log(R + 1) + M) tuple comparisons and O((R + L)K)
key checks, including empty inputs and excluding NULL keys. A comparison reads
up to K value pairs and their compared text prefixes. A cartesian byte preflight
visits each input cell once, independently of the product size. Output costs
O(MC + B). Sorting can reach the work limit at a comparison count that depends
on the native sorting schedule. Failed admission or an attempted fast route
has bounded cost and preserves the reference path's first error.

The index and optional outer match flags use O(R) auxiliary storage. An
ordinary candidate traversal needs only constant temporary row ordinals in
addition to its descriptors, flags and output. A depth-first evaluation retains
at most one completed sibling per ancestor plus the current inputs and
output. Retained row space is bounded by the sum of those admitted stage
extents and the expression subquery retention limits. A successful join
emission debits one work unit per physical output cell plus one per full
64 bytes of that cell's accounted payload. Across all stages and dependent
invocations, `W <= 10,000,000` shared work units therefore bound aggregate
join output to `W` copied cells and `64W` accounted payload bytes. Live storage
also includes bounded row blocks, derived SELECT results and temporary query
representations. The plan retains the descriptors of all source nodes for
its lifetime. With `N` such nodes, at most `N * 10,000` physical column slots
can be described, independently of admitted result size. A node with C physical
columns and Q exposed qualifiers requires O(C log(C+1) + Q log(Q+1)) name
comparisons to describe its schema and scopes, with each comparison bounded
by the compared identifier lengths. Expression and projection binding add
the traversal of their syntax, indexed name lookups and expanded slots. The
join adds no storage I/O beyond the underlying source and SELECT paths.

The [implementation](../../../src/execution/executor.cpp) refines column
identity with ordinal-keyed private columns, typed merged output, duplicate
multiplicity, pair encounter order and checked limits. The [common SQL
fixtures](../../../tests/sql_logic/common/relational-joins.slt) check explicit
rows for all join modes and mixed nested forms. The [property
oracle](../../../tests/property_tests.cpp) independently enumerates pairs
over nullable keys. [Rejection
fixtures](../../../tests/sql_logic/glifistore/relational-join-errors.slt)
and the [native integration suite](../../../tests/relational_integration_tests.cpp)
exercise name and type errors, alias widths and transaction read dependencies.
Streaming and reordered joins, wider native performance comparisons and
SQL:2023 qualification remain open.
