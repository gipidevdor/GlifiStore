# Algebraic execution and physical strategies

- Status [I]. Local verification is tracked separately.
- Requirements GFS-SQL-001, GFS-OPT-001 and GFS-MODEL-001.
- Composition [system algebra](system-algebra.md).
- Authority [scalar comparisons](sql-comparison-predicates.md),
  [row predicates](sql-row-predicates.md),
  [SELECT ordering](select-ordering.md) and
  [private mutation staging](memory-point-update-transactions.md),
  [copy-on-write rows](delta-row-directory.md) and
  [V3 index insertion](v3-primary-index-insert.md).

## Contract

The logical comparison maps a determined order to a SQL Boolean. An order
has exactly three signs. Each ordinary comparison is a subset of those
signs. Swapping operands reflects less and greater and preserves equal.
Complementing a relation in the determined order domain inverts its truth.
An undetermined comparison remains UNKNOWN under SQL negation. A distinct
comparison handles NULL by an explicit policy before applying equality or
inequality. NULL placement in ORDER BY is a separate ordering policy.

An ordinary row comparison visits the determined field prefix. For order,
an encountered NULL pair yields UNKNOWN. For equality, UNKNOWN is carried
until an unequal field decides the result or the row is exhausted. For
null-safe equality, two NULLs agree and exactly one NULL decides inequality.
The general reader resolves all operand expressions in source order before
this fold. A typed reader can borrow just the reached fields after binding
proves that skipped field reads have no checked effects and accounts for
their reference visits. Each reached TEXT pair retains its byte charge.

Membership uses equality in the existential fold. ANY and ALL use the same
fold with their own comparison relation and identity. The result is decisive
on a true witness for ANY or a false witness for ALL. Otherwise an UNKNOWN
input takes precedence over the identity. All admitted candidates still
evaluate in source order. NOT IN complements a determined answer and
retains UNKNOWN. These laws govern values. They grant no permission to
reorder work, skip a required evaluation or suppress the first diagnostic.

The Boolean chain is `FALSE < UNKNOWN < TRUE`. AND takes the lesser verdict
and OR takes the greater verdict. Their identities are TRUE and FALSE.
NOT exchanges the extremes. Direct Boolean operators, quantified comparison
and BETWEEN apply the same verdict algebra. BETWEEN computes and charges
each original comparison in source order, then combines two signs for an
asymmetric interval or both orientations for a symmetric interval.

## Values and observations

Let `S = {less, equal, greater}` be the set of determined signs. A relation
`R ⊆ S` accepts a sign exactly when it belongs to `R`. Reversal `ρ` swaps
`less` and `greater` and fixes `equal`. For every admitted relation and sign,
`R(s) = ρ(R)(ρ(s))`, `ρ(ρ(R)) = R` and
`ρ(S ∖ R) = S ∖ ρ(R)`. A missing sign produces UNKNOWN for both
`R` and its complement. An ordered row fold reverses a determined sign
when corresponding operands are swapped. Equality and null-safe row
comparison preserve the verdict of equality or inequality under reversal.
Their nonzero signs are an implementation detail of distinctness.

On the Boolean chain, conjunction and disjunction are associative,
commutative and idempotent. Negation is an involution and exchanges them
through De Morgan's laws. Those equations apply to verdicts that already
exist. Evaluation still has an ordered observation consisting of the
encounter order or the first rejected guard, the logical work prefix, and
the effects on private and visible owners.

| Layer | Observation required for refinement |
| --- | --- |
| Binding | Same admitted domain, parameters, NULL policy and first rejected operand. A proof belongs to the exact statement, argument span and live owner. |
| Evaluation | Same verdict or ordered output, same debit at a boundary shared with later operations, and the same first failing evaluated expression. A skip needs a proof that every omitted visit is free of observable effects and that its logical debit is settled in the required phase. |
| Mutation | Same checked logical change and visibility boundary. A declined or failed private action preserves earlier staged statements according to the transaction model. |
| Physical resources | Keep allocation, worker and I/O failure in the phase where the relevant component permits it. Use the existing recoverable or indeterminate outcome for that phase. |

If operation `A` succeeds and settles its observation, the sequence `A`
then `B` starts `B` with that result and remaining work. If `A` fails, the
sequence delivers its diagnostic and never starts `B`. This is the
sequencing rule for effects. It differs from composing two already
produced Boolean verdicts.

## Refinement and transition discipline

| State and guard | Transition and outcome |
| --- | --- |
| `Bound`, the ordinary binder admitted the expression, parameters and schema | Produce the comparison relation and its NULL policy for this call. Borrow the AST, immutable arguments and checked owner only while they are live. |
| `Bound`, an independent physical strategy proves its required shape | Create a private descriptor. Ordered access needs the live generation's order witness. Packed access needs the admitted width and type. Mutation needs private ownership and the same binding and validation as its reference path. |
| `Bound`, a physical guard cannot prove its conditions | Decline without charging work or changing a visible owner. Continue with the ordinary path. |
| `Evaluating`, one reader or ordered lookup is admitted | Apply the same comparison or order fold. Preserve encounter order, the exact logical work before an observable limit, and the same first failing evaluation. Retain the checked order and result bounds through pagination. |
| `Evaluating`, the declared work, result or resource limit fails | Return the ordinary checked outcome. Discard private output or the failing statement's candidate as required by its existing model. |
| `Prepared`, a mutation strategy starts private staging | Guard the provisional write-set entry in the local scope. Install the candidate by a nonthrowing move, then retain the entry. A decline or exception removes only the newly added entry. Commit and indeterminate I/O handling follow the existing transaction authority. |

Use constrained, statically selected readers, matchers and staging strategies
where each implementation shares an operation contract. A runtime selection
may choose a strategy once at the proven boundary. Keep per-cell algorithm
cost and allocation independent of the number of registered strategies.
Fallible binding, borrowed ownership and physical access stay explicit.
No retry, background scheduling or I/O is added by the comparison algebra.

Selecting a relation compares a bounded operator spelling and needs constant
space. Its law applies in constant time to a determined sign. For a row
of degree `D`, the comparison fold inspects at most `D` field pairs and
uses constant state apart from the reference operand storage. Text comparison
time depends on the bytes inspected by the reached pairs. For `L` candidate
expressions the quantified fold visits `L` comparisons, carries constant
factored state and retains the costs of each expression and comparator.
Physical access and rejected speculation obey their component bounds.

The common operand normalizer borrows a direct column and its other
operand, records orientation and admits a column on the right only where
the strategy allows reflection. Typed readers independently admit
literals, bound arguments or authorized correlation. The direct unary
point strategy implements the same orientation, key domain and fixed-work
proof. It keeps its checked scalar binding in the hot routine, following
the paired native measurements. Compound tuple and conjunction
strategies share component admission. The same relation determines an
interval endpoint's side and inclusivity in a residual or an ordered-key
window.
Normalization keeps the existing left-to-right binding and rejection
boundaries. It visits a constant number of AST links, allocates nothing
and never mutates the bound expression or the borrowed arguments.

The bounded key conjunction returns the logical work per row only when it
finishes the admitted tree and fills its required slots. A binary tree
with `L` direct comparison leaves has `L−1` conjunction nodes and costs
`3L + L−1` expression visits. A tuple equality of degree `D` costs
`3 + 2D` visits. Each physical consumer carries the charge from its proved
shape. A declined visitor discards the private descriptor before the
statement's work counter is modified.

### Ordered composite equality windows with one range comparison

The eager INNER JOIN preview can admit a bound tree of AND with one to
seven opposite-input column equalities and one opposite-input column
comparison using `<`, `>`, `<=` or `>=` in any leaf position. Both inputs must be
uncorrelated and admitted by the existing non-null BIGINT shape.
Normalize a reversed comparison by reflecting its relation once during
binding. Capture all lanes of each reached row through the same checked
resident or private paged reader as the corresponding all-equality preview.
Index only the equality tuple, retaining original right ordinal as the
tie-break. Keep the final lane by original ordinal under statement ownership.
It cannot affect tie order. No borrowed page survives a read.

The determined signed order has exactly three outcomes. Strict comparisons
accept their designated sign. Inclusive comparisons also accept equality,
so equal values survive in their full encounter multiplicity. Reflection
exchanges signs and preserves equality. It never increments an endpoint,
including the maximum BIGINT, and does not change the eager visit count.
Reject disequality, same-side operands and any residual with arithmetic
before preview admission. Check both orientations, equality at the boundary
and first-error preservation for a fallible inclusive comparison.

Bind the original ON in source order before extracting any coordinates.
Begin with an empty private descriptor. Append each direct equality before
the optional final range lane, displacing that one lane by a single slot.
At each prefix, the equality coordinates retain their original order.
The first range appends its reflected relation and coordinates. Reject a
second range, unsupported leaf or ninth coordinate and discard the private
descriptor. Commit only a fully admitted tree with at least one equality.
The immutable SQL tree remains in written order. On the admitted non-null
domain all direct comparisons are total. Associativity and commutativity of
AND preserve the decision. A tree with D comparisons has D-1 eager AND
nodes independent of association. Failure of a coordinate read or
the complete debit proof leaves the original expression in control of the
first reached error. Test reversed leaves against the ordinary traversal
including a failing range before a disjoint equality.

The ordinary debit is one per left row plus 4D−1 per Cartesian pair even
when equality fails. Before committing this debit, prove the row, cell, byte
and output-work limits for **all** equality hits, including residual rejects.
Any rejected proof, NULL or speculative failure restores the ordinary
nested traversal at its original budget and first failure. On an equality
hit every equality is TRUE. Apply the shared signed order relation
to the captured final lanes with the original eager 4D−1 units already
reserved. This step performs no input reads, arithmetic on keys, allocation
or work debit. Emit only TRUE in left then right encounter
order. Output owns and charges exactly the admitted rows. Arithmetic,
subqueries, disjunction and other fallible expressions keep ordinary order.

For L left rows, R right rows, E equality pairs, W output columns and M
survivors, the admitted cost is O(D(L+R) log(R+1) + E + MW) for a fixed
bound schema, with O(L+DR) temporary storage. At most L+R additional signed
values occupy 40 KiB. Private paged inputs require at most D key-cell
reads per input row during preparation plus the ordinary output reads
for survivors. Each cell retains its existing page path and pin costs.
The original
preview caps (4096, 1024) bound preprocessing before fallback. Skew can
make E = LR. Conservative admission bounds E by the output allowance even
when M is zero. Verify duplicate order, reversed operands, extremes,
exact work and one unit short against the eager expression route.

#### Cooperative settlement of admitted equality windows [I]

The [owner's shared grant](v3-concurrent-select.md) can be sampled after
the residual decision and any required pair have settled. The preview
already owns the complete checked predicate debit. Keep it unchanged for
an empty, partially filtered or fully emitted interval. A settled candidate
has finished the ordinary emitter or is FALSE under the total signed proof.
The next coordinate is the next permutation position in the same private
window. Pause neither speculative tuple access nor the preview sort.
If the admitted interval is empty, the left probe itself is settled at
its final private boundary. This covers both a missing equality run and
a run proved wholly disjoint by the optional range check. Count one
grant step for that left ordinal, independent of the number of skipped
candidates. A surviving window still settles exactly once per reached
candidate including a FALSE residual, with no trailing probe step.
For L admitted windows, H retained candidates and E empty windows, visit
H + E settlement points with E at most L. Never iterate over eliminated
pairs to charge a scheduling counter. The total logical debit already
includes every rejected pair. The check adds O(L) time, O(1) space and no
extra I/O outside reached grant handling.
Indeterminate health on return retires the stage before any later operation.
An earlier emitter error wins. An uninterrupted healthy replay preserves the
entire observation, including the original work counter and ordered bag.

The same completion law holds for the ordinary keyed walk. Settle the
comparison debit, the shared pair admission, then the right-preservation mark.
An optional repeated-key run performs the same equality debit immediately
before the emitter. The lower debit belongs to the preceding lookup, and a
terminal mismatch remains after the complete accepted run. No intervening
grant can authorize their repetition. A miss settles after any left extension.
The caller retains the key permutation and every checked private operand.
At most one constant-cost counter visit per indexed hit, miss, settled right
entry and preservation slot preserves the operator's original bounds. A
declined preview can add only its ordinary adoption-free preprocessing
before the synchronous fallback. Worker strategy and work authority stay
independent of this caller-thread counter.

#### Recover disjoint equality windows under skew [I, opt-in]

Refine only the existing bounded INNER preview above. A low-cardinality
equality key can exhaust its conservative output allowance even when every
range comparison fails. Preserve the original guards, prepayment law and
ordinary nested route. Require one bound range lane and two complete resident
inputs. Exclude fallible private sources, including ordinal pairs, scratch
pages and private transaction row callbacks. Require total signed cells,
validated input widths and one immutable statement owner through emission.
Keep the qualified dispatch unchanged before native comparison.
`DatabaseOptions::enable_join_window_pruning` selects this candidate
only at open. The default is false. Borrow the immutable setting through
the statement coordinator, independently of worker count and storage.
Apply it to autocommit and private SELECTs, including admitted INSERT
sources. It authorizes no plan change on fallible inputs. A paged owner
must have staged both inputs without scratch, pair coordinates or a
private row callback. Neither owner publishes this fact or changes the
reevaluation of prepared calls. EXPLAIN keeps its existing conditional
equality-plus-range description. It has no visited row or skew evidence.

| State and guard | Action | Successor |
| --- | --- | --- |
| Original preview admits every equality hit | Keep its original proof and visit order. | Ordinary preview, no extra pass. |
| First excess over the pair allowance, ineligible input | Retire the preview before the next speculative input read. | Ordinary nested route with its initial work and empty output. |
| First excess, eligible input | Finish collecting consecutive left windows without a logical debit. Retain the original permutation, residual arrays and right tuples. | Complete private evidence or ordinary fallback on any failed capture. |
| Complete evidence | Visit each right equality run once. Record the greatest right residual for left less or at most, the least for left greater or at least, in the run head's spare final tuple lane. | An attained favorable endpoint per run. Equality lanes remain unchanged. |
| One left window | Ignore empty intervals before dereferencing an ordinal. Apply the bound relation to the left residual and its run endpoint. Empty the interval only on FALSE. Otherwise reserve its entire original length against the remaining pair allowance by subtraction. | A conservative witness or immediate ordinary fallback on excess. |
| All retained windows fit | Commit the full ordinary predicate debit once. Traverse surviving windows in their original order with the original right residuals and the common pair emitter. | The original JOIN result or the first reached output failure. |

Let A be the original remaining work and P = L + (4D−1)LR. Require
L ≤ A and LR ≤ floor((A−L)/(4D−1)) before forming P. The existing extent
caps prove LR representable and the output width W is positive. Start
with B equal to the lesser of the checked intermediate row limit and
floor((A−P)/W). Each nonempty window fits in R. Its most favorable right
endpoint is an actual member of that equality class. Monotonicity proves
that failure there rejects every member, including equal endpoint ties
under strict comparison. Use the same signed order primitive on reflected
operands without adding to or subtracting from either key. Keep every
potentially matching window intact. Its encounter order, repeated rows and
TRUE decisions are unchanged. No NULL, cast, subquery, nullable outer
extension or expression with a reachable failure qualifies.

If F pairs remain in these windows then M ≤ F ≤ B, every emitted payload
fits and every prefix fits P + MW ≤ A. The exact eager conjunction and
emitter debits are unchanged. Even discarded pairs consume all 4D−1
units. Admission cannot suppress an earlier row or work error. Preflight
uses only owned signed lanes after complete capture, with no second source
read, allocation or I/O for the refinement. A declined proof restores
ordinary diagnostic precedence. After settlement an emitter or downstream
failure abandons private output with the same encounter prefix and without
replay. The private pruning pass adds no cancellation point. A window
emptied by that pass receives the same single completed-probe step at
admitted replay as any empty equality range. A declined proof receives
none before fallback. No extra retained proof or shared mutable state is
introduced.

The extra pass costs O(DR + L) time and O(1) extra space within the original
preview owners. Total admitted time becomes O(D(L+R) log(R+1) + F + MW).
All-disjoint hot runs can give F = 0. A single surviving right extreme
per window can leave F = LR and force ordinary fallback even for small M.
A failed proof adds the bounded preparation and pass to the ordinary
O(DLR + MW) traversal up to the reached guard. Output ownership and I/O
keep their existing bounds. Compare exact ordered bags, diagnostics and
debits under all four relations, reversed inputs, duplicate extrema,
empty windows, all-disjoint runs, a lone accepted extreme, and competing
work and intermediate limits. Compare native Release time and memory for
the declined control, the originally admitted route and skewed inputs.
Native performance qualification and any default change remain open.
The [verification matrix](join-window-verification.md) covers the exact
order and ordinary failure oracles. In addition, compare an exact physical
work boundary and a one-unit short admission under the candidate flag.
For a completely rejected run keep paying its complete logical cost.
Use a duplicate dense bucket plus one sparse run and all signed endpoints.
A late inability to fit a nonempty peer group declines even when the
would-be answer has room. No cancellation, cooperative handoff or owner
borrow is allowed during the speculative pass. When only a bounded number
of candidates survive, these are the only ones requiring settlement
visits. This changes scheduling opportunities under contention.

`predicate_order.hpp` implements the determined relation and nullable row
fold. `executor.cpp` uses that fold for both owning expression evaluation
and bound integer field reads. It also supplies the eager quantifier, bounded
key conjunction, shared ordinal slice and fixed-work window admission.
`database.cpp` supplies the scoped write-set guard for private staging.

The finite law checks exercise the admitted comparisons on all three signs
and UNKNOWN, the Boolean laws on its finite domain, and row-fold results
and visited prefixes over short field-order sequences. The SQL and engine
oracles exercise compound predicates, ordered windows, exact work limits,
diagnostic precedence and staged state. The native performance contract
protects the measured paths under their separate latency and RSS limits.

### Compound ON differential schedule

Exercise the complete signed comparison oracle under both resident and
durable ownership. Isolate those owners in two concurrent-profile test
processes to keep the existing native per-process time cap. Run all SQL
forms, all row and work boundaries, and all failures under each owner.
Hold cardinalities and encounter order fixed. The original standalone
selector still runs both owners in sequence. Independent scratch roots
avoid shared table state. The logical and aggregate test work remain the same.

### Mixed ON witness with duplicate signed endpoints

For GFS-SQL-001, exercise the current ordered-window and ordinary routes in
`tests/relational_integration_tests.cpp`. Retain one statement snapshot for a
self JOIN with 66 complete non-null signed rows in eleven equality classes.
Each class alternates three signed minima and three maxima in insertion order.
The first class has nine strict survivors in three left runs of three right
ordinals. Check this bag under reflected range-first and equality-first
spellings. Require every duplicate in explicit final order. Force ordinary
eager evaluation by conjoining TRUE and compare its complete bag.
The existing preview guards admit 66² candidates and 396 equality hits of
width six at full work.

Replace the first two right maxima in the first class with an unknown key
and an unknown residual respectively. Each left minimum still meets the
last maximum once. A LEFT extension preserves the other three rows exactly
once with NULLs. A fallible right negation on the first minimum must still
raise BIGINT overflow when the equality is FALSE or UNKNOWN. A later
division and a final filter cannot mask that earlier diagnostic. Verify
under both resident and file owners. Retain the existing eager work-boundary
oracle for the unchanged physical strategy. Native execution of this fixture
remains to be verified.

### Relational window assignment under contention [I]

Refine [ranking windows](sql-ranking-windows.md) for a synchronous
[paged grant](v3-concurrent-select.md#settled-relational-window-ordinals).
Before ranking keep the original admission for N retained rows and K
value slots, then consume N K logical units once before allocation. Iterate
the original specifications. A keyless ROW_NUMBER settles after its checked
encounter-position write. A keyed ordinal settles after that specification's
complete ordering pass, partition and peer decisions, all reached rank
slot writes and predecessor assignment. An equal-key run has one step per
encounter ordinal even when several functions share a specification.
For each keyed sort settle one separate step after the typed key helper
returns, scratch is destroyed and the encounter tie decision is complete.
Retain the same sequential sort, comparator type, operand order and work
charges. Preserve private permutation progress and return the saved boolean
only after healthy reentry. A failed comparison unwinds before settlement.
Do not yield inside key evaluation or between two slots. An empty input,
rejected admission or failed ordinal contributes no completed step there.

Invariant after a settled prefix: the original permutation, output cells,
ordinal, predecessor, partition position, rank gaps and dense ranks equal
uninterrupted execution. Every reached comparison uses its ordinary debit
at its original position. A healthy return advances exactly once. A failed
grant abandons the private arrays before subsequent evaluation. No safe
point catches or reorders a reached comparison, allocation or storage error.
For D specifications and J reached successful ordering decisions the
additional caller cost is O(N D + J) time and O(1) space, with D at most K
and J in O(D N log(1+N)) for complete sorts. There is no new SQL charge, storage transfer,
speculative fallback, worker acknowledgement or replay of projection.
Initial sorting and the final private output retain their ordinary costs.

### Relational GROUP BY membership under contention [I]

Refine ordinary grouped evaluation over [paged statement operands](v3-concurrent-select.md#settled-relational-grouping-input).
At each candidate evaluate the reached residual with its original typed
arguments, NULL semantics and work budget. FALSE or UNKNOWN has completed
the visit. TRUE or absent WHERE must first complete the ordinary membership
operation. The latter includes key retrieval, comparison debits, reached
map or private index writes, ordered membership and any lookup witness.
Observe the scheduling grant only after this entire callback returns.

Invariant on a settled prefix: encounter ordinals, retained representative,
membership, aggregate counters, comparison witnesses, private operator
credits and remaining statement work equal ordinary execution. A successful
grant advances exactly once, with no row replay, re-probe, catalog lookup
or debit. A failure during this visit precedes its observation. A failure
at a completed grant discards private state before the next predicate.
No new poll occurs during fallback admission, pointer comparison, private
page transfer or sorted group emission. Without an active paged gate the
settled prefixes have their ordinary uninterrupted behavior.

For N visited ordinals and H reached membership updates, H at most N,
retain all predicate, key-comparison, storage, output and fallback costs.
Add O(N) constant-time caller observations and O(1) space with no additional
SQL work, page read or group storage. A zero-row source contributes zero
steps. Shared-gate reentry follows the existing 8,192-step statement bound.
