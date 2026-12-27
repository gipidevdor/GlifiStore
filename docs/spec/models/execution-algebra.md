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
