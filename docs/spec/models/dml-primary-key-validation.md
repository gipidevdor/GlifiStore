# Bounded primary-key validation for generic DML

The generic INSERT and UPDATE paths validate a private table candidate in
logical base-then-delta order. This model refines
[scalar execution](frontend-tooling.md#fe-exec-scalar-relational-execution-i).
The [append batch](transaction-append.md) and
[point update](memory-point-update.md) paths keep their existing admission
guards and fall back here when ordinary execution is required.

Let `R` be the number of admitted rows and `C` the schema width. The
validator holds a read-only borrow of the schema, base, delta or materialized
rows for the complete visit. The private key index never outlives that borrow.
Tables with a primary key use ordinary `Value` cells. The compact BIGINT
format is admitted only by a schema without a primary key. Its temporary
`Value` conversion is never retained in the key index.

| State and event | Guard, transition and outcome |
| --- | --- |
| Admit | Preserve checked row count, cell count and schema ordinal resolution. A candidate with the keyed compact BIGINT layout violates the storage invariant and is rejected as corrupt before any key borrow. |
| Visit row | Validate the row width and all `C` cells before checking its key. With no primary key, advance to the next row. |
| Ordered, first or increasing key | Keep the stable address of this key as the only membership state and advance. |
| Ordered, equivalent key | Reject with the existing duplicate-key constraint diagnostic at this row. |
| Ordered, decreasing key | Replay the already accepted prefix in traversal order into the common bounded membership container. Retest the current key. Enter indexed mode on success. |
| Indexed, key visit | Admit a unique key or return the duplicate-key constraint diagnostic at its existing row position. Stop on the first failure. |
| Finish or reject | Release the private membership. The caller retains its existing ownership, rollback and publication transitions. |

Use the ordering of the validated `Value` variant, including its type
alternative, for ordered admission and the collision fallback. This preserves
the identity used by the former variant hash and equality, even for an admitted
REAL cell carrying a BIGINT alternative. Finite DOUBLE and signed zero,
DECIMAL at its admitted scale, checked temporal values and embedded-zero TEXT
keep their existing identity. The prefix comparison rejects no row before its
other columns have been checked. Replay reads only the prefix whose rows passed
all guards. Expression, coercion, parameter and publication checks still occur
at their earlier or later boundaries.

Schema and cell validation uses `O(C + R C)` work, excluding string and type
costs already carried by individual cells. A sorted key prefix uses constant
membership space and at most one comparison per later row. A comparison can
read the shorter TEXT key in full. After the first inversion, the index borrows
stable key addresses and uses at most 32 probes per insertion or reinsertion.
Geometric growth replays `O(R)` slots in total. When a probe limit is reached,
one-way promotion uses an ordered set and gives `O(R log(R + 1))` key
comparisons in the worst case independent of hash distribution. The container
uses `O(R)` metadata and retains no TEXT copies. See the
[catalog key model](catalog-ordered-bigint-keys.md#bounded-disordered-membership)
for the shared membership invariants. No index state is persisted.

Refinement evidence compares successful ordered and disordered DML, first
diagnostic and failed-statement isolation, keys across base and delta, signed
zero and variant-sensitive keys. Native measurements separate narrow, ordered
and disordered fixtures and retain exact row and diagnostic oracles.
