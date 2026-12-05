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
Ordinary key cells retain their `Value` representation. The compact BIGINT
refinement below uses stable native signed key addresses when the delta
shape proves every column is non-null BIGINT.

| State and event | Guard, transition and outcome |
| --- | --- |
| Admit | Preserve checked row count, cell count and schema ordinal resolution. Reject a native delta with an incompatible schema before any key borrow. |
| Visit row | Validate the row width and cells under the selected representation before checking its key. With no primary key, advance to the next row. |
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

## Native BIGINT keys

Status [I] implemented refinement of DML validation and key consumers. An
admitted all-BIGINT NOT NULL delta can store its primary key along with the
other signed words. The delta retains its logical row order through
deletion gaps and snapshot transfers. A consolidated primary column remains
an ordinary, stable `Value` owner.

| State and event | Guard, transition and outcome |
| --- | --- |
| Admit native delta | Check the schema supports native words. At the first delta row check its shared logical row width. Existing base visits precede this delta-width check. Every signed bit pattern meets the admitted type and nullability constraints. |
| Ordered or indexed, native key visit | Borrow the signed word from its delta block or the signed alternative of the already checked consolidated cell. Use signed comparison and the established bounded replay and membership algorithm. No scratch variant becomes a stored key. |
| Plan point, range or append | Resolve the same checked owner, key ordinal and logical row. Borrow the native key where present. Preserve the existing order witness and work guards. For native point replacements and deletes, use the canonical nine-byte width per admitted cell. |
| Reject or finish | Release all local key borrows before the next write or owner transfer. An existing lookup or persistence witness has only its original authority. Preserve the first checked outcome. |

For `D` native delta rows, validation replaces the `D*C` scalar schema
visits with one width check after the shared schema admission. Keyed
validation still reads one signed key per row in the ordered case. If it
finds an inversion, apply the same bounded replay and tree fallback to
stable signed references. This keeps `O(R)` worst-case membership space
and `O(R log(R+1))` worst-case key comparisons. Ordinary fields still
validate individually, including all base cells. Native point lookup
keeps its bounds for dense and sparse keys or an indirect index. There is
no added I/O, output owner or SQL work unit.

The [engine witnesses](../../../tests/engine_tests.cpp) exercise native
keys after deletions, sorted and inverted appends, duplicate replay across
a consolidated base and native delta, a rejected later row, exact ordered
windows and pinned reads. The fixed-width point tests compare preparation
with complete encoding and reopening.
