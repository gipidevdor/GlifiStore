# Memory primary-key lookup [I]

- Authority [Client semantics](../client-semantics-v1.md) and [operational model](../operational-model-v1.md)
- Composition [Delta block ownership](delta-row-ownership.md) and [fixed point batches](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/models/fixed-width-point-batches.md)

## State and owners

`Q = {Unavailable, Dense, Ordered, Permuted, Found, Absent}`. A lookup belongs to one
validated in-memory table's logical sequence of delta primary keys. It binds
the primary column and row count. It owns either the encounter order witness
or a shared immutable vector of one `u32` visible ordinal per row. The vector
orders exact homogeneous keys and contains each ordinal of the sequence at
construction once. A table with an immutable column base uses ordinary
execution. The physical key bytes remain in the table's own row blocks.
Each probe retains the table owner for its entire borrow, including
comparison against TEXT values.

A checked value domain contains nonnull BIGINT, finite REAL, TEXT, or BOOLEAN
according to the one bound primary column. The order and equality use the
engine's native comparison for operands of that exact type, including signed
integers, equal signed zeros, and exact TEXT bytes. The SQL planner handles
NULL as a checked miss and delegates mixed-type comparisons to ordinary
execution. Discovery neither coerces values nor evaluates a
predicate or assignment. It cannot change a SQL error, unique-key rule or
snapshot dependency.

Packed and generic BIGINT rows expose the same signed key through a
representation-aware borrow. Permutation building and lookup compare the
stored integers directly when the whole delta is packed. Gap translation
is part of every packed ordinal access. Point UPDATE writes the already
validated signed value through its detached block, preserving key position
and owner lifetime.

For a nonempty, strictly increasing BIGINT sequence, a distance of
`row_count - 1` between its endpoints proves that each step is exactly one.
Compute the distance by subtracting the converted unsigned 64-bit endpoints.
Their established signed order makes this the exact mathematical distance
even across zero or across the complete signed domain. A dense witness adds
one flag to the checked, bounded column and row count. The first key remains
in the row owner.

## Guards and transitions

| Source and guard | Action and result |
| --- | --- |
| Private checked memory mutation, eligible row-only table | Validate the table's cells and logical extent. Observe adjacent keys in encounter order. If keys strictly ascend, record the column and count without allocating a vector. |
| Eligible checked sequence with an inversion | Sort bounded visible ordinals while borrowing checked row cells. Check adjacent equal keys in the sorted order. Install the immutable vector only after validation succeeds. |
| Validated memory candidate with no primary key or a column base | Keep the lookup unavailable. The ordinary key check validates the candidate. |
| Strictly increasing, nonempty BIGINT keys with exact endpoint distance | Mark the order witness `Dense`. A successful ascending append recomputes the endpoint guard and can leave either `Dense` or `Ordered`. |
| Proven ascending BIGINT append | After a successful private append with the exact catalog extent, record its new column and row count under the same ordered or dense guard. |
| Non-key update preserving row ordinals and key bytes | Reuse the lookup through copy-on-write. An observed table revision retains its existing conflict guard. |
| Permuted, eligible point DELETE, no retained coordinates and at most 256 keys before the edit | Copy the bounded survivor permutation once, decrementing encounter ordinals above the removed row. The next lookup follows the direct ordinal search. |
| Other permuted, eligible point DELETE with at least two survivors | Locate the live sorted rank and prepare the bounded successor deletion coordinates. Share the immutable original permutation with the predecessor. Install the coordinates only after the row removal succeeds. |
| Permuted, eligible point DELETE leaving zero or one survivor | The survivor sequence is ordered. Prepare its witness directly and release the candidate's reference to the permutation. |
| Generic mutation changing keys, ordinals or placement | Rebuild for the changed table as part of successful private validation. Publication of other tables keeps their existing owners and immutable metadata. |
| Dense, eligible same-type probe | Reject keys below the first by signed comparison. Compute unsigned distance from the first and return it only when below the checked row count. |
| Other ordered or permuted, eligible same-type probe | Binary search the bound row order. Return the exact ordinal on equality and `Absent` otherwise. |
| Probe with no matching witness or inadmissible shape | Return `Unavailable` for ordinary execution. |

Uniqueness uses the same typed key equality as standalone catalog validation.
An invalid or duplicate key rejects before publication. A failed sorted-index
allocation reports `limit` before consuming the predecessor. File catalog
encoding, decoding, validation and page plans retain the existing bytes and
key validation. Lookup metadata is never persisted. A catalog of unchanged
tables does not acquire new metadata as a side effect of another table's edit.

### Bounded deletion coordinates

For `H` removals since a permutation was built, keep `H` entries containing
two independently sorted coordinates. The first is a boundary in live key
order. If the removed original ranks are `p[i]` in ascending order, their
stored boundaries are `p[i] - i`. The original rank for live rank `r` is
`r + upper_bound(boundaries, r)`, where the upper bound denotes the number of
boundaries at or below `r`. The second coordinate is the original encounter
ordinal of a removed row. A retained original ordinal `o` maps to the live
encounter ordinal `o - lower_bound(ordinals, o)`. The paired coordinates at
the same index need not identify the same removed row. These transforms
resolve live ranks without ever inspecting a removed key or its released
TEXT cells.

A gap boundary is the number of survivors before the removed position. The
same coordinate law applies in encounter order to the
[delta directory](delta-row-directory.md) and in key order to a permutation.
The empty boundary sequence induces the identity map. A consecutive group of
removed positions can have equal boundaries. Count the whole equal group
when translating its boundary. The first strictly greater boundary identifies
the end of the current contiguous live run. Removing live rank `r` leaves
boundaries at or below `r` fixed, adds `r`, and decrements every boundary
strictly above `r`. All decremented values are positive before subtraction.
This gives the same map as removing the selected position from an explicit
survivor sequence. Two schedules removing the same original positions have
the same boundaries when each removal uses its own current live rank. The
law preserves logical coordinates across layouts. It does not interchange
SQL error order, row ownership or publication events.

A deletion inserts its live key rank after equal boundaries, reducing every
later boundary by one. It separately inserts its original encounter ordinal
in increasing order. The new coordinates are immutable after staging. A
failure leaves the previous coordinates and lookup intact. The enclosing
row directory limits point deletions to one block of gaps, at most 64. Its
fallback rebuilds the material row and key order when that limit is reached.
Other mutations that change ordinals rebuild the lookup or install an
independently checked ordered witness. No rank or ordinal metadata is
persisted. An unfragmented permutation follows the direct ordinal search.

After the first retained rank gap, a probe may borrow exact cells at original
physical ordinals when the immutable permutation length equals the current
physical row extent. At construction there were no pre-existing holes if
these extents agree. The directory preserves its physical extent across
eligible point removals and non-key updates. The rank translation supplies
only surviving original ordinals. With this guard every comparison uses the
admitted physical slot, and only an exact hit needs the original-to-live
translation for the caller. A DELETE can use the same comparison route while
its predecessor remains stable. If the permutation was built over already
gapped rows, the original ordinals describe the live sequence at construction.
That case translates through current encounter ordinals and the row directory.

With `N` live keys and `H` retained gaps, binary search uses `O(log(1+N))`
key comparisons and `O(log(1+N) log(2+H))` coordinate work. Key comparison
may read the shorter TEXT key and each row lookup may independently resolve
bounded row-directory gaps. Point preparation adds `O(H)` time and `O(H)`
new bytes to stage the coordinate map. The direct branch copies at most 255
surviving ordinals at an admitted small size. It avoids rank masking and
coordinate searches on small lookups. The shared permutation retains four bytes per
original row shared across pinned snapshots, and new coordinates retain
eight bytes per removal plus owner metadata. Both paths use one participant
and no I/O at this stage. Snapshot publication and the ordinary gap-limit
fallback retain their existing resource bounds.

## Refinement obligations

Exercise ordered and unsorted admitted keys across the bounded row range,
duplicate rejection, exact hits and misses, mixed domains, and retained readers
through private mutation and publication. Check ascending batched append,
generic changes to key membership and placement, and mutations to non-key
values preserving the lookup. Exercise both signed endpoints, zero crossings,
and gaps introduced by append or by removal. Compare the incoming statement and durable
file behavior with ordinary execution. Evaluate performance after correctness
by checking in-memory point execution at varied row counts and preserving the
compact memory bound of four ordinal bytes per unsorted row plus ownership
metadata. For bounded deletion, exercise adjacent sorted and encounter ranks,
front and tail removals, repeated misses, a rebuild at the gap limit, pinned
snapshots and boxed TEXT cells whose storage is released by deletion. Compare
physical and logical borrowing against exact hits and misses for permutations
built before and after the first row-directory gap.
