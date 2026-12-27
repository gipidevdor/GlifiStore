# Shared immutable table columns

- Status [I] implemented after prior review
- Requirements GFS-TX-001, GFS-CONC-PUB-001, GFS-SQL-001, GFS-PERF-RSS-001
- Composition [engine ownership](engine-concurrency.md), [delta rows](delta-row-ownership.md), [V3 catalog recovery](v3-sql-catalog-recovery.md)

For each catalog table, `Q = {Empty, Building, Owned, Destroyed}` with initial
state `Empty`. In `Empty` the handle owns no column storage. In `Building` a
private SQL CREATE or catalog decoder owns an ordered vector of column
definitions. In `Owned` one or more table handles own the same immutable
vector. Its ordered names, types, key flags, nullability and lengths describe
the table's rows. Modes are memory and file operation, with identical
ownership rules. Table identity, revisions and row visibility belong to the
enclosing catalog model.

| State and guard | Transition and outcome |
| --- | --- |
| `Empty`, CREATE or decode starts | Build a private column vector in statement or wire order. Apply the existing count, identifier, type and other schema checks at their existing stages. CREATE's duplicate-name set borrows from the unchanged, live statement. |
| `Building`, complete vector available | Construct its shared immutable owner and install it. Enclosing validation decides whether the table enters the catalog. If allocation or validation fails, the private candidate is discarded and live catalog owners retain their schema. |
| `Owned`, catalog copy or disjoint merge | Copy only the owning handle. Move operations transfer the handle and leave its source empty. Existing snapshots and the candidate see the same ordered columns. |
| `Owned`, read or encode with retained table lifetime | Borrow a constant range or element. The borrow ends before its handle moves, changes or is destroyed. Results and persistent bytes follow the existing caller contracts. |
| `Owned`, a private owner assembles replacement metadata | Build a separate vector and replace the handle after construction succeeds. Other owners keep their original vector. Published SQL has no schema edit operation. |
| `Owned` or `Empty`, destruction | Release the handle. The last owner releases the vector and its names. No owner waits for another snapshot to release it. |

An admitted table still has one to 10,000 columns. Its immutable schema
needs a single vector and shared allocation record, with one handle per
table copy. Copying an owned handle allocates no column storage. Decode
reserves the checked column count when the remaining bytes can contain
the minimum encoded definitions. The condition controls only allocation.
Borrows outside the live range are caller precondition violations. Immutable
elements can be read by parallel workers under the existing catalog
publication and reader-lifetime rules. The last-owner release does not
change publication, row ownership or commit ordering.

## Shared name resolution

When adopting a column vector with more than 256 definitions, prepare a private
array of one unsigned 16-bit ordinal per definition. Sort the ordinals by the
exact column name, breaking ties by original ordinal. Install the vector and its
completed ordinal array together as the immutable owner. A schema of at most
256 definitions has no ordinal array. Assignment and last release still act on
one shared owner, so neither generation copies nor pinned snapshots replicate
the array.

In `Owned`, name resolution borrows the same vector and uses either binary
search by name in the ordinal array or a linear scan for a short schema. The
stored ordinals form a permutation of `[0, C)` for width `C`, each fits in 16
bits under the schema ceiling, and the ordering never changes after installation.
Resolution returns the first matching definition in declaration order or an
absence. It performs no allocation or mutation. All other schema iteration
remains in declaration order. The ordered array exists only in memory and is
reconstructed on decode. Failure to allocate the array leaves the previous
owner intact and follows the enclosing CREATE or decode allocation contract.

For `C > 256` adoption needs `O(C log C)` name comparisons and `2C` bytes for
the ordinal array, plus its allocation overhead. Name resolution needs
`O(log C)` comparisons per lookup. For `C <= 256`, each lookup retains the
bounded linear search. Both bounds count identifier comparisons, whose cost
also depends on bytes inspected. A reader stores no statement-private index
or key text and cannot extend schema lifetime through an ordinal lookup.

Refinement requires the same column order, metadata, SQL binding and exact
catalog bytes. Verify allocation-free schema copies through element identity,
separate replacement metadata with a pinned copy, and a wire round trip.
Exercise wide schema admission, SELECT, paged reopen and concurrent catalog
publication. Measure a wide immutable schema with multiple live snapshots to
separate schema retention from row or result allocation. The bound is per
shared schema, and native process RSS also includes the other live owners
and allocator overhead.
