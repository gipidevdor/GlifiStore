# Memory primary-key lookup [I]

- Authority [Client semantics](../client-semantics-v1.md) and [operational model](../operational-model-v1.md)
- Composition [Delta block ownership](delta-row-ownership.md) and [fixed point batches](fixed-width-point-batches.md)

## State and owners

`Q = {Unavailable, Dense, Ordered, Permuted, Found, Absent}`. A lookup belongs to one
validated in-memory table's logical sequence of delta primary keys. It binds
the primary column and row count. It owns either the encounter order witness
or a shared immutable vector of one `u32` visible ordinal per row. The vector
orders exact homogeneous keys and contains each ordinal once. A table with an
immutable column base uses ordinary execution. The physical key bytes remain in
the table's own row blocks. Each probe retains the table owner for its entire
borrow, including comparison against TEXT values.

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
is part of every packed ordinal access. Point DELETE remaps visible
ordinals as before. Point UPDATE writes the already validated signed value
through its detached block, preserving key position and owner lifetime.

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
metadata.
