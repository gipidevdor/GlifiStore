# Composite primary keys

The table schema owns the ordered column ordinals of its composite primary
key. A composite has at least two distinct members. Each member is a declared
non-nullable scalar column. A schema without a composite uses the existing
column flag for its optional unary key. Scalar point and paged SQL witnesses
require that flag. Composite and unary declarations are exclusive.

## Owners and states

The SQL parser owns column names through binding. The admitted AST and table
carry the key ordinals in constraint order. A table candidate owns its schema
and row sequence. An immutable generation retains both for its readers.
Key validation borrows components from that candidate until validation
finishes. Its state holds the length of an admitted ascending prefix or a
private ordered membership structure of logical row ordinals.

| From and guard | Action and successor |
| --- | --- |
| `Declared`, column references are distinct, present and non-nullable | Bind in constraint order and install the descriptor in the private schema. A column with default nullability becomes non-nullable. Reject an explicit NULL declaration. |
| `Prefix`, next tuple compares greater than the admitted predecessor or there is no predecessor | Admit its ordinal and extend the prefix. |
| `Prefix`, next tuple compares equal to the predecessor | Reject the duplicate at its encounter position and discard private work. |
| `Prefix`, next tuple compares less than the predecessor | Replay the admitted prefix into bounded membership and check the new tuple. The new state is `Indexed`. |
| `Indexed`, next tuple is absent | Admit its ordinal. Equality on all key components rejects the row. |
| `Prepared`, a delta-only owner has an admitted strict key sequence | Retain a witness on that owner. A fresh append can compare its first tuple to the checked tail, then check only the appended range. |
| `Prepared`, a row key can change | Invalidate the witness before any later append can borrow it. Revalidate through the ordinary candidate path before publication. |
| `Prepared`, all rows and constraints fit the admitted extents | Publish under the existing transaction authority. A failure before publication leaves the previous candidate or generation visible. |
| `Open`, a tagged schema and its rows pass extent, shape, scalar and uniqueness checks | Admit the exact key order in the recovered generation. Reject malformed descriptors and duplicate keys before exposing the new catalog. |

Tuple order is lexicographic in declaration order. A component uses the
existing scalar equality and ordering after type and domain checks. This
includes canonical DECIMAL and temporal values, finite DOUBLE with either
sign of zero, and byte-wise TEXT. Only equality of every component is a
duplicate. Composite diagnostics arise at the first complete tuple in
logical encounter order. The ordinary catalog reads its base column by
column, then admits the base tuples before decoding delta rows. Delta
checks the tuple after the complete row, or at the last component when the
reader can establish its validity in that row. Unary diagnostics retain
their established physical cell order.

Memory and ordinary durable tables can use the same schema with either
boxed or native BIGINT storage and with a consolidated base. Rejected
parsing, preparation and recovery discard private state. WAL outcomes,
revision checks and publication follow the owning transaction model.
No retry, new worker or shared mutable index is required by the constraint.
Copying a table and its unchanged row sequence transfers the order fact.
Reopen derives it from the visited rows. A checked append can transfer the
witness to the appended owner after validating the exact new tail.
The experimental scalar paged SQL path uses the ordinary catalog route for
composite tables. Offline paged conversion rejects an unsupported composite
before staging a destination.

## Checked permutation and point predicates

A successfully validated delta-only owner may retain its key order as
an immutable vector of 32-bit encounter ordinals. The validation tree
already orders those ordinals. Export it once without comparing or
copying tuple cells. Strict encounter order uses only its checked size.
When independent catalog validation encounters an existing permutation,
compare its live ordinals with the tree before keeping that witness.
If optional export cannot allocate, retain the valid catalog without the
permutation. The ordinary and paged wire representations stay as specified
in ADR 0047.

| From and guard | Action and successor |
| --- | --- |
| `Indexed`, a new tuple lies between verified adjacent tree nodes | Insert at that checked position. Equality rejects before admitting the row. Otherwise use ordinary ordered insertion. |
| `Prepared`, all delta rows are admitted | Keep the current validated order for this owner or derive a strict prefix or exact permutation from the validated rows. A base segment or unproved private edit discards the witness. |
| `Append`, the existing owner and staged complete rows pass extent and key admission | Keep the strict tail route when eligible. Otherwise sort only the incoming ordinals and merge with the existing key order. Stage the new order and byte extent before appending cells. |
| `Append`, a tuple collides or the speculative route cannot prove admission | Use ordinary execution, which preserves the first checked diagnostic and publishes only a validated candidate. |
| `PointDelete`, the retained rank maps to the hit ordinal and the delta admits a gap | Prepare the successor by compacting a short permutation or sharing the original positions with a bounded deletion mask. Install the witness only after the row is detached. |
| `PointUpdate`, the assignment changes ordinary values only | Keep the same key order. An assignment to a key member uses the ordinary candidate validator. |

The deletion mask shares the existing rank and encounter coordinate model
used by unary keys. Its size is bounded by the delta's admitted gaps.
The rank is obtained from the same probe that located the row. A copied
catalog and pinned reader share the original immutable vector. A full
rebuild invalidates ordinal metadata when it cannot prove the mapping.

The point route borrows the witnessed delta owner. It binds a row equality
or a [conjunction of direct equalities](key-comparison-conjunction.md)
covering the complete primary key.
Every leaf pairs a key column with a direct literal or parameter of the same
scalar domain or NULL. Each key column occurs exactly once. A bound TEXT
operand proves a zero extra comparison debit through its actual length or the
declared column limit. The bounded binder accepts at most the inline row
degree. Partial, repeated or computed predicates use the ordinary scan.

Bind values in constraint order, including for a permuted predicate.
An admitted NULL produces a miss. Otherwise lower-bound the lexicographic
sequence through its direct or retained positions and check the candidate.
The result is a checked miss or exactly one ordinal. A tuple equality costs
three expression visits and two visits per component. A conjunction evaluates
both inputs even when one is false or unknown. Every visited row charges three
visits per direct equality and one per AND node. The exact debit for `K`
components is `4 K - 1`. Charge the
prefix through the hit before projection or replacement, and the remaining
suffix when the reference operation would visit it. Offset, fetch, result
errors and work rejection retain their ordinary order. A point UPDATE of
non-key columns and an admitted point DELETE preserve the order fact. A
key-changing update uses the ordinary constraint validator.

For `K` admitted components, binding uses bounded stack storage and
`O(K²)` upper-bound name comparisons within the inline degree. A probe takes
`O(log(1 + R))` tuple comparisons and no extra I/O. With `D` retained
deletions, translating ranks and borrowing visible rows can add
`O(log(1 + D))` coordinate work per comparison. The reference work debit
remains proportional to the rows logically visited. Extent calculation,
copy-on-write and durable checkpoint work follow their existing contracts.

## Bounds and refinement

Let `K` be key width, `R` the visible row count and `B` the total bytes in
corresponding TEXT prefixes read during a tuple comparison. Admission bounds
`K` by the schema width, checks unique ordinals in bounded schema space and
checks row geometry before visiting keys. Tuple comparison stops at the
first unequal component and takes at most `O(K + B)` work. A strictly ordered
sequence takes one comparison per row and constant membership space. On the
first inversion, the already validated rows are replayed once. Ordered
membership bounds the worst case by `O(R log(1 + R) (K + B))` time and
`O(R)` retained ordinals, with no copied TEXT or full row keys. Appending
`A` ascending tuples to a witnessed delta takes at most `A` comparisons
including the checked tail. An unordered append requires at most
`O(A log(1 + A))` incoming comparisons. Exponential steps followed by
binary search in each bracket use `O(A log(1 + R/A) + A)` tuple comparisons
across the nondecreasing gaps in the old suffix. Success emits the
`R + A` ordinals of its new contiguous owner. Existing contiguous ranks
are copied directly. With `D` deletions, translating a rank costs
`O(log(1 + D))`. The transient sort holds at most `A` ordinals and a pinned
reader can retain the prior permutation. A failed speculation adds its
checked preparation cost to the ordinary candidate bound. Comparison
scratch and intermediate work stay private to the operation. Descriptor
storage is `O(K)` per owning schema and wire overhead is two bytes per member
plus the count. The check adds no independent I/O.

Refinement witnesses cover prefix and inversion, duplicate mixed tuples,
each scalar's normalization, explicit NULL, duplicate names and references,
malformed descriptor counts and ordinals, rollback, pinned readers,
consolidation and cold reopen. Validation checks accepted state and the
first error. Benchmark ordered and disordered fixed-width and mixed keys,
including small inputs and existing unary controls. This model records
the assumptions for the implementation under GFS-SQL-001, GFS-TX-001 and
GFS-STORAGE-001. The witnesses do not constitute a formal proof.
