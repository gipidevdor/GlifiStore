# Checked paged GROUP BY membership

- Status **[I]** for the qualified durable SELECT route.
- Requirements GFS-SQL-001 and GFS-FINAL-PAGED-HTAP-001.
- Composition [checked private rows](v3-private-sql-rows.md),
  [qualified membership topology](sql-select-quantifier.md), and
  [paged statement results](v3-paged-statement-results.md).

Equal bound key tuples identify one group using the ordinary NULL,
typed comparison and logical work rules. Each group retains its first
encounter as representative and its members in increasing source order.
Emission follows the same key order as the ordinary map.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Qualified library and durable input | Admit checked private group links and bucket pages for large grouped sources and ranked grouped output. Ordinary resident, small unranked and unqualified routes retain their existing implementation. | One private index, or the ordinary route before scanning. |
| Encounter selected row | Run WHERE in its existing order and compare the candidate key against the reached representatives. Use the same candidate-before-node and node-before-candidate calls as the qualified map. Link a new representative with the same tree rotations and no additional key comparison. | The same key groups, comparison debits, and SQL failure order. |
| Accept a member | Update one checked bucket for its representative, count and tail. When aggregates need members, link the earlier tail to the new source ordinal. Count-only groups keep only bucket metadata. | A checked forward chain in original input order. |
| Emit a reached bucket | Visit the topology in key order. Borrow its checked first ordinal and cardinality. Resolve member links only when the ordinary aggregate reads them. For ranking, retain the bucket ordinal in the window's private pages and reconstruct a local descriptor from the statement's live index when projecting it. | The ordinary HAVING, projection and result outcomes and exact stopping point. |
| Storage failure | Reject the private execution at the reached scratch transfer. | No partially published result or tree reuse. |

The topology uses one bounded fixed-width cell per representative and
separate pages for bucket metadata. An input ordinal has at most one
successor link. Link reads check the owner and page checksum, then the
group extent and strict forward progress. A group that has no demanded
membership adds no replay I/O. Repeated aggregates restart from the
first member only when their existing encounter order does so.

For `N` input rows, `G` groups and `M` selected members, the qualified
route retains the exact `O(N log(G+1))` search and at most
`O(G + M)` private fixed-width cells. Scratch payload memory is bounded
by fixed page windows and one active replay descriptor per demand.
Comparison cost includes the typed key components and TEXT bytes
reached by the original operator. Actual scratch failures add no
speculative SQL evaluation or retry.

Verify qualified comparison traces through rebalancing, repeated and NULL
keys, early WHERE errors, HAVING without member reads, ranked and non-ranked
groups, and matching results and work boundaries across resident and paged
input owners.

## Repeated signed key membership

The qualified paged group index can retain a small lookup witness for a
unary BIGINT key. The stage and its bound key column remain immutable
through collection. Sixteen direct-mapped slots can each identify one exact
signed key, its admitted group node, the current representative count and
the charged comparison count of a completed existing-key lookup. The
representative count identifies the insertion-only tree topology generation.
Equal signed keys have identical ordering against every representative.
The comparator consumes one work unit for each reached BIGINT or NULL
key comparison.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Reach a selected row with 1 to 16 established groups and a BIGINT cell | Borrow its checked signed key and check the matching slot. | The original lookup follows a miss, including a NULL cell or slot collision. |
| Slot matches the exact key and topology generation | Debit its previously witnessed existing-key comparison work before invoking the same checked bucket update and membership linking as the ordinary lookup. | The same count, representative, increasing input chain and budget rejection boundary. |
| Ordinary existing-key lookup completes | Record its returned node and actual comparison debit for the current generation. | One reusable witness for that signed key. |
| A new group is inserted | Advance the representative count, invalidating all earlier generations. At group 17, stop testing slots. | Later comparisons use the new topology and original logical work. |
| Rejection or completion | Retire the inline witnesses with the group index. | No cached authority survives the statement or supplies aggregate results independently of the checked bucket and immutable source. |

This reuses the witnessed comparison debit only for successful existing
lookups on the qualified map topology. Its comparator has no effects other
than the debit and reading immutable typed keys. For a hit with an
insufficient remaining budget, the same work diagnostic occurs before any
membership update. Reached scratch faults are physical failures of the
private stage. Key lookup reuse does not change aggregate, WHERE, HAVING,
projection or ordering evaluation order; it retains the first
representative, full member chain, and ordinary fold and overflow
handling. NULL keys and wider or different typed tuples keep the ordinary
lookup. Collision, topology change, and high cardinality require no retry.

For N input rows and G groups, the physical key reads and comparisons
retain the worst-case `O(N log(G+1))` search bound, with at most one extra
key read per eligible row. A hit takes constant physical lookup work.
With at most sixteen recurring noncolliding keys, each insertion can
invalidate at most sixteen slots; collection after the last insertion
takes one checked key read and one ordinary bucket/member update per hit.
The auxiliary witness space is constant. The existing `O(G + M)` private
cell allowance for M members and scratch-page window bounds are unchanged.

For a qualified nonranked paged source with a unary nonnullable BIGINT
group key and at most 16,384 input rows, the ordinary resident membership
map can use native signed keys when the source has spilled or retains
pair coordinates. The existing packed BIGINT map and its comparator
apply directly. Read each selected key from the immutable stage once,
then use the signed order and the original key comparison debit. The
map visits the same qualified comparison topology as its ordinal-key
counterpart. A new key owns its exact signed value; the first encountered
member remains the representative. NULL and other key domains, small
in-memory inputs, ranked contexts and larger inputs keep their ordinary
admission. The first selected key is read when it enters the map, even
if the initial empty-map insertion requires no comparison. Reached
private read failure can therefore precede a later physical access.
Logical work, WHERE visits, bucket order, member fold and first SQL
failure remain unchanged. For M selected rows and G groups, key reads
take O(M) and comparison work remains O(M log(G+1)); membership retains
its existing bounded resident ordinal extent and O(G) key descriptors.

## Physical fusion boundary

A grouped JOIN completes its matcher and intermediate row, byte and work
admission before collecting selected group members. Collection completes in
encounter order before HAVING, projection and result-window evaluation
visits groups in key order. A streaming aggregate fold interleaved with
matching could reject its comparison charge before a later JOIN admission
failure. Folding SUM during matching could also encounter an overflow in
a group whose aggregate evaluation would have been skipped by HAVING or
FETCH, or visit errors in a different group or projection order. Preserving
those boundaries requires separate admission witnesses and deferred fold
outcomes with exact work debits for every reached group and demanded
expression, including changes in topology and intermediate overflow.
The [fixed-width pair coordinate strategy](v3-paged-joins.md#fixed-width-pair-coordinates)
keeps those phase boundaries and checked membership replay. It retains
pair coordinates for independently owned, fully staged committed named
operands with sufficient lifetime, avoiding intermediate typed payload
copies while meeting the original complete JOIN admission.
