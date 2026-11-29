# Fixed-width point UPDATE on snapshot v2

- Status: implemented
- Requirements: GFS-PAGE-WAL-001, GFS-STORAGE-001, GFS-TX-001
- Authorities: [container v2](../storage-v2.md), [transaction authority](engine-concurrency.md)

## SQL admission and catalog coordinates

The ordinary catalog and transaction own every table and row. A fully encoded
or decoded ROW or HYBRID table can carry derived row coordinates when it has no
base segment, every column is `BIGINT NOT NULL`, and one `BIGINT` primary key is
strictly increasing in delta order. Each cell occupies a one-byte v2 value tag
and an eight-byte value. The coordinates are the first row offset, fixed row
stride and primary-key ordinal. The metadata owns no row or page and has no wire encoding.
An eligible empty delta uses the same coordinates and contains no match.

The immutable published catalog binds those coordinates to its exact encoded
payload. Complete encode and decode derive coordinates from the codec cursor
after the delta count. Each row's validated primary key determines whether the
directory is admitted. Successful complete encode replaces metadata only after
the whole catalog has passed validation. Edited transaction candidates may carry
stale coordinates from their base. They are never inputs to point preparation.

| Transition | Guard, effects and outcome |
| --- | --- |
| ordinary -> ordinary | Complete encode or decode finds an unsupported table shape or non-increasing keys. Leave that table's fixed-width coordinates absent. |
| ordinary -> indexed | Complete encode or decode succeeds with eligible validated geometry and key order. Record in-memory coordinates for the exact payload, with its existing generation. |
| indexed -> ordinary execution | UPDATE lacks one non-key assignment, a predicate of the form `primary_key = BIGINT literal/parameter`, valid input geometry, or a matching key. Use ordinary statement handling for execution, errors and affected count. |
| indexed -> rejected | For a matching eligible key, the existing parameter validation, predicate binding, RHS binding, work accounting, expression evaluation or type coercion rejects the statement. Preserve the prior transaction state. |
| indexed -> prepared point | Locate the matching row by binary search. Use existing binding, expression evaluation and coercion on that row. Derive the eight-byte value offset after its unchanged tag. Return the ordinal, column, offset, old and new BIGINT. |

The skipped integer equality predicates use three executor steps each. Charge
the skipped prefix before the selected row's predicate and RHS, and the skipped
suffix before checking parameter count. Bounds keep those charges representable.
Successful replacement preserves row and column counts, types, encoded length,
ordering, primary-key uniqueness and all other values. No reader borrows from a
mutable row, snapshot cache or page. No extra key directory is allocated.

## Integration and refinement

The point plan accompanies one successful statement based on the immutable
published snapshot. The normal private candidate still owns rows and supports
read-your-writes. A later mutation outside the [point-batch contract](fixed-width-point-batches.md) clears the plan. At commit, the current
catalog and file must still correspond to the planned generation before using
the byte offsets. An unrelated commit can move byte offsets even when the
table revision stays stable, so a generation change selects the ordinary path.
The visible publication boundary and recoverable transaction outcomes belong to
the existing authority.

Refinement requires exact agreement with full encode on length, generation,
tag and value bytes for every admitted point. Compare normal SQL work and error
outcomes at matched and missed keys, bad parameter counts, invalid RHS values,
boundary BIGINT values and unsupported shapes. Verify stale-generation fallback,
unmodified previously pinned readers, and exact reopened bytes. Staging copies
catalog entries and detaches the affected [delta block](delta-row-ownership.md).
