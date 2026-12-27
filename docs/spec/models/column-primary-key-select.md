# Ordered BIGINT primary-key reads on a consolidated segment

The [point](ordered-bigint-point-select.md) and
[window](ordered-bigint-range-select.md) paths also admit a single immutable
column segment with no delta rows. The new witness is the primary column
ordinal on the segment. Installation or checked decode can record it after
establishing strict signed BIGINT order in physical row ordinal order. The
witness borrows the existing logical cells and adds no key array or wire field.

| State and event | Guard, transition and outcome |
| --- | --- |
| Consolidation prepares columns | Column construction and all admitted worker jobs finish. For a BIGINT primary key, reuse an ordered witness of the exact old delta when available, or check adjacent keys in the completed column. A non-increasing pair leaves the segment unmarked. Installation and commit retain their existing guards. |
| Decode reads the base primary column | Each cell has passed type, tag and key validation. The existing per-key admission has verified strict order over the complete base column. Store the ordinal on the private segment. All remaining fields, including any delta, still require normal validation before publication. |
| Point SELECT after normal binding | Admit only the existing streaming-row or eligible filtered-count equality shape, with a matching BIGINT primary key and a literal or bound BIGINT. A checked dense interval yields a direct ordinal. An ordered gapped column uses binary search. Project a hit at its original physical ordinal. |
| Bound point hit on the base, empty delta | Settle the ordinary predicate prefix. For a schema whose columns are all nonnullable BIGINT, a direct projection with zero effective OFFSET and no DISTINCT or existence check can settle all its cell work before allocating the result row. The remaining work must admit every cell. Gather the exact signed cells at the hit ordinal in bound output order. Apply the existing FETCH and suffix debit. |
| Point hit where direct projection is declined | Use the ordinary point-result projection to preserve the established work and failure order. This includes computed expressions, DISTINCT, positive OFFSET and insufficient work for the whole projection. |
| Ordered-window SELECT after normal binding | Require a single ascending order key on the same BIGINT primary column, the admitted inequality, fixed-width direct projections and the existing result and work-budget admission. Evaluate precisely the requested ordered window. |
| Read guard fails | A missing witness, nonempty delta, unsupported projection or shape, or unavailable work proof selects the ordinary path. An earlier min/max exclusion already charged the fully skipped base and keeps the ordinary empty scan. Existing mixed, out-of-order and update paths retain their existing ownership and traversal. |

The witness belongs to the immutable segment. Inserting a new row produces a
delta; it cannot extend the range of the witness. A later consolidation can
certify the replacement segment. An older snapshot retains its own segment
and delta for its lifetime. Writes continue to use their existing admission
checks and do not use the column witness to address a row in the delta or
on disk.

An admitted pure key predicate has the same virtual work cost as the row
walk. A streaming hit charges its original prefix before projection and the
eligible suffix afterwards. An ordered window accounts for every logical
predicate, direct projection cell and the qualified native comparator work.
Result admission, output ordering, type and OFFSET/FETCH semantics and the
first failing checked operation retain the reference outcomes.

The direct projection borrows the same pinned segment as the point
lookup. One admitted row of at most 10,000 signed BIGINT cells fits the
existing row, cell and byte limits. Each direct column visit costs one
step, and typed cell reads cannot fail. Successful whole-projection
admission therefore proves that no intervening work or payload guard can
reject. The typed copy constructs one owning row with the same allocation
order as ordinary projection. It uses O(C) time and the existing result
storage for C projected cells, with constant extra space and no retained
metadata, workers or I/O.

With `R` stored rows, the preparation check on an unproven segment is
`O(R)` in one column and constant additional space. Decoder verification
reuses the existing key validation at no additional scan. A dense point or
boundary lookup needs constant work; a gapped lookup takes `O(log R)`
fixed-width comparisons. An admitted window also visits the requested
projection cells it returns. These costs exclude normal SQL binding,
consolidation, persisted read and publication.

Verify dense and gapped signed keys including endpoints, reversed predicates,
pruned misses, ordered range pagination, direct column order and aliases,
FETCH and OFFSET, projection failure, old and mixed
snapshots, an unordered consolidated input and direct witness checks after
decoding. Use exact outputs and comparator-work oracles already required by
the linked paths, with measured native controls for both layouts.
