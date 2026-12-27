# Key comparison conjunctions

- Status [I]. Local verification is tracked separately.
- Requirements GFS-SQL-001, GFS-OPT-001 and GFS-MODEL-001.
- Authority [composite primary keys](composite-primary-key.md) and
  [ordered TEXT windows](ordered-text-range-select.md).

The reference is the ordinary eager WHERE evaluator over the bound statement
and its checked row owner. A scalar comparison has two operands, one relation
and three expression visits. Changing `argument < column` into
`column > argument` preserves the relation and its debit. Equality and
inequality are invariant under operand reversal. A tuple equality uses the
same key argument checks and retains the debit of the two row constructors
and their fields.

| State and guard | Transition and outcome |
| --- | --- |
| `Proposed`, the caller holds the required live key order | Admit a fixed number of scalar comparison leaves and traverse binary AND nodes in left-to-right order. Borrow each column expression and available argument from the statement or live parameter span. Ordinary binding settles every operand before evaluation, including when a mutation prepared its candidate access path before binding. |
| `Fold`, a leaf has one direct key column and one constant operand | Normalize the relation to column-left form and attest the declared comparison domain, including fixed work for TEXT. Dispatch its key position, relation and argument to the requesting access path. |
| `Fold`, complete point or prefix window | The point requires one equality per member. The window requires one equality per leading member and two opposite bounds on the last member, all on non-null TEXT columns and with non-null arguments. The consumer rejects repeated or missing positions and bounds. |
| A leaf or bound is outside the proof | Decline without changing the catalog or consuming SQL work. The ordinary path determines the exact result or first diagnostic. |

With `L` admitted leaves, the original eager conjunction visits `3L` leaf
nodes and `L−1` AND nodes. The same charge applies to every grouping and order
of these comparisons. Admission proves that each comparison costs three
visits, including the zero extra TEXT debit. The runtime point probe treats
a NULL key argument as a miss, which preserves WHERE selection. The window
requires exact TEXT endpoints before computing candidates. Diagnostics and SQL
work remain in the caller, which settles them for the chosen scan or window.

At most five leaves are admitted for the inline key degree of four.
The pending stack needs one slot per admitted leaf. A split is checked against
the sum of pending, accepted and replacement leaves before pushing both
children. A failed fold visits at most `2L−1` nodes, uses constant scratch
and does no row I/O. For key degree `D` and maximum identifier byte extent
`C`, a successful fold uses `O(LDC)` time to resolve names and
`O(L)` bounded scratch. The borrowed arguments outlive the fold and the
synchronous access path.

Verify point and interval outcomes with reassociated and permuted AND nodes,
reversed comparison operands, embedded NUL, an absent member, repeated
members and an argument beyond the fixed-work proof. Compare rows, precise
work-limit rejection and first invalid-operand diagnostics with the ordinary
path. Exercise the same forms through memory and reopened file owners.
