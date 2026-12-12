# Ordered BIGINT range as an independent join input

- Status [I] implemented and locally exercised.
- Requirement GFS-SQL-001.
- Composition [join evaluation](relational-joins.md), [bound ranges](bound-select-range.md),
  and [the ordered BIGINT window](ordered-bigint-range-select.md).
- Evidence [native V3 storage comparison](../../../engineering/evidence/native-v3-storage-gaps-local-2026-12-12/README.md).

Binding admits both derived operands and the outer join before any row
evaluation. An independent named-derived operand can consume an exact
conjunctive interval from a pinned strictly increasing, nonnullable
BIGINT primary key. Order, comparison, NULL, output and join semantics
follow the existing range and join contracts.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Bound independent JOIN operand over one named table | Require the current ordered key witness, an exact two-sided BIGINT range, borrowed fixed-width projections, and no grouping, ranking, sorting, DISTINCT or effective pagination. | Checked navigation or ordinary evaluation. |
| Checked navigation | Resolve both bounds by the ordinary checked direct key helper. Admit the entire output and its work with the existing window plan. | Private candidate or original evaluator. |
| Admitted window | Debit the lower of ordinary predicate work and the bounded searches plus normal range work for each candidate. Gather projections in encounter order and charge their normal output work. | Same join operand values. |
| Earlier check fails, disallowed shape or insufficient work | Preserve ordinary evaluation and its first error. | No partial state or new error ordering. |

This source uses an indexed range as its logical work unit. It charges an
endpoint and binary-search bound per endpoint, plus ordinary predicate
work on matching rows, capped at the ordinary predicate charge. Skipped
rows have no residual expression work.
Unindexed or correlated operands, any residual conditions and the public
direct SELECT retain their ordinary accounting. The bounded operand can
newly fit the shared statement allowance. Downstream charges stay exact.

For N input rows and K matching rows, navigation needs O(log(N + 1))
comparisons, with a constant comparison count for dense keys. A packed
delta with D retained gaps can spend O(1 + log(D + 1)) at each probe or
projected cell to resolve its row-directory address. With C projected
columns, materialization emits O(K × C) cells and applies the same
addressing cost. A rejected attempt adds only the bounded searches
before falling back. The searches allocate no memory and perform no I/O.

Verify dense, sparse and reversed ranges, private and consolidated
ownership, a million-row self-join, and unsupported fallback behavior.
