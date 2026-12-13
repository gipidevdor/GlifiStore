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
