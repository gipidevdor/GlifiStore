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

## Checked V3 projected range scan

The paged path can verify an independent named operand before staging its
entire underlying table. It admits the same two-sided BIGINT primary-key
interval and a projection of direct BIGINT NOT NULL columns. It uses a
fresh cursor over the statement's checked epoch. The cursor reads the
sorted distinct key and projection ordinals, checks live locator order
and accounts for the complete original row shape. Consolidated records
fault the required column pages. Inline delta records validate the
entire fixed-width record before selecting the admitted cells. Other
row record encodings use the complete checked decoder.

Read each live key and require strict increase. Keep the matched rows in
a private paged owner under the ordinary result-row and cell limits.
Check the source layout and the final row count before settling the
same direct window plan. A mixed consolidated and delta source, key
inversion or insufficient extent or work admission discards the
candidate and uses the ordinary route at its original logical position.
Successful admission charges the reference range and projected cells
before transferring rows in encounter order. Reached physical faults
retain their V3 cursor diagnostics. Consolidated columns outside the
admitted lanes are outside this operator's page read set.

For N live rows, C distinct selected lanes and K matches, discovery
does one checked locator pass and reads at most N × C values from the
consolidated columns. An inline row layout reads the complete row pages
and validates their fixed-width streams, gathering only the requested
columns. Temporary payload I/O is proportional to the matched
projection, with row/cell limits enforced before private retention.
Each declined attempt is bounded by one projected cursor traversal
before ordinary fallback. A second derived operand can perform its own
verification under the same epoch.

## Reuse of a verified narrow result

The database owner can retain four completed small narrow results under
its file serialization lock. The key compares the retained epoch's full
anchor and catalog root, the exact catalog table name, the primary
ordinal, both signed endpoints and their inclusivity, and the complete
ordered projection ordinal list. Every call binds its own syntax and
arguments before looking for a key. The file owner stays fixed through
the database lifetime. The anchor names the immutable root descriptor
in that owner, and the catalog root identifies the admitted namespace.
Entries own compact signed cells and the checked live row count. The
cache carries no epoch or page pins.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Bound narrow request, matching completed entry | Recompute the same direct range and projection work from the current budget and the entry's verified counts. | On admission, transfer the exact projected rows in encounter order. On decline, run the ordinary route at its original logical position. |
| No matching entry | Perform the checked projected scan and settle ordinary admission. If the result and key fit the cache allowance, prepare private compact storage while transferring its rows. | Only a verified, complete and successfully transferred candidate can replace an entry. |
| Capacity, optional allocation failure or rejected scan | Preserve the ordinary result or rejection. Replace a cache entry only after a successful private preparation. | No partial state or new SQL diagnostic from optional retention. |

Each entry holds at most 128 rows, 64 KiB of signed cells, a 1 KiB table
name and 256 projection ordinals. Round-robin replacement bounds the
live cache even with a mix of pinned transaction epochs. An older
transaction may reuse its exact root after a commit. A different root
binds and verifies its own rows. Entries never extend the lifetime of a
root. A hit keeps the normal metadata binding and output construction;
it avoids the projected full key scan. Cold runs retain the same
verification cost.
