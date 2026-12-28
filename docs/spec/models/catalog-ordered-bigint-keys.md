# Ordered primary-key validation in the SQL catalog

- Requirements GFS-ARCH-001, GFS-STORAGE-001 and GFS-MODEL-001.
- Sources [catalog validation](../../../src/catalog/catalog_validation.cpp) and [bounded borrowed keys](../../../src/core/bounded_borrowed_keys.hpp).
- Composition [logical catalog checks](catalog-count-validation.md) and [V3 recovery](v3-sql-catalog-recovery.md).

A synchronous catalog validation checks unary key cells in encounter
order. It visits base rows before delta rows and admits each key's
type and constraints before comparing it. The catalog owns every
borrowed key through the call. A native BIGINT slot supplies a signed
value directly. A TEXT key uses its borrowed string bytes.

| State and guard | Action and result |
| --- | --- |
| Ordered, first or greater key | Keep the endpoint and advance the validated prefix. |
| Ordered, equal key | Report the duplicate at the current visit. |
| Ordered, lesser key | Replay the previously checked prefix into bounded membership and test the current key. Enter membership mode on success. |
| Membership, new visit | Insert the borrowed key. Reject duplicates at that visit. |
| Outer rejection | Discard private lookup and count state. The first checked diagnostic determines the result. |

An increasing prefix proves uniqueness with constant auxiliary memory.
Its endpoint is optional, so every signed coordinate is admissible.
An inversion replays exactly the prior admitted prefix once.
For other scalar keys, the same transition uses the checked typed
ordering. Composite constraints use the separately bound tuple relation.
The V3 recovery builder proves unary equality and cardinality with the
checked native index before invoking the logical catalog checks.

<a name="borrowed-membership-during-decoding-i"></a>

## Bounded disordered membership

A power-of-two table holds references to stable keys and their hashes.
At most 32 probes resolve an insertion or trigger promotion to an ordered
set. A growth attempt reuses the same bounded probe rule. Promotion moves
key references from occupied slots and releases the temporary hash table.
Admitted row count bounds capacity, and the typed comparator retains
the original duplicate relation after promotion.

An admitted ordered sequence takes one visit per key. A promotion may
need logarithmic comparisons per retained key. Scalar comparison costs
still depend on the admitted key extent. Tests cover signed endpoints,
order inversions, duplicates, mixed base/delta rows and typed reopen.
[Catalog tests](../../../tests/catalog_tests.cpp)
