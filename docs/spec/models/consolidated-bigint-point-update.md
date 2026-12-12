# Point updates in a consolidated BIGINT segment

- Status [I] implemented and locally exercised.
- Requirements GFS-TX-001, GFS-SQL-001 and GFS-STORAGE-001.
- Decision [ADR 0050](../../adr/0050-consolidated-bigint-point-update.md).
- Composition [point update](memory-point-update.md), [dense columns](consolidated-bigint-columns.md)
  and [V3 point publication](v3-sql-point-update.md).
- Evidence [native V3 critical review](../../../engineering/evidence/native-v3-critical-review-local-2026-12-12/README.md).

Use the existing checked UPDATE binder and exact comparison. An admitted
source is a validated base-only table with a strict nonnull BIGINT primary
key and contiguous, nonnullable BIGINT storage for all columns. The
predicate compares its key with a literal or bound BIGINT or NULL.
Assignments leave the key unchanged. Each RHS reads the original row.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Validated source, eligible equality and unchanged key | Locate at most one ordinal using the pinned strict key witness. Charge the ordinary prefix before evaluating a matching row, then the ordinary suffix and parameter-count check. | Ordered prepared replacements, a checked miss or the ordinary diagnostic. |
| A matching row, all replacements validated | Copy the segment's column owner directory. Detach each assigned dense column, install the exact cell and recompute that column's existing BIGINT summary. Share the untouched contiguous arrays and their summaries. | A fully assembled private segment. Before installation, allocation failure preserves the previous working view. |
| A checked miss | Preserve the segment and its extent. Register the same successful statement and table dependency as the ordinary UPDATE. | Zero affected rows. |
| Private result ready | Retain the checked consolidated prefix, key, RowId, schema and catalog extent. Install privately through the existing transaction authority. | New private view with untouched arrays shared. Pinned readers and rollback retain the original values and layout. |
| Sole successful point mutation, admitted durable witness | Validate and publish one replacement record and its V3 ancestor paths. Require the exact persisted consolidated prefix and preserve it in the new descriptor. | Ordinary old-or-target recovery and durable commit outcomes. |
| Unsupported shape | Use the ordinary execution or file planning path at the corresponding boundary. | Existing ordered diagnostics and outcomes. |

A published segment lends only const cell spans. Builders own their
mutable arrays exclusively, and settlement completes before any segment
is shared. Private editing clones each changed array before any mutation.
Unchanged keys retain the previous strict-order witness. Duplicates,
NULL checks, assignment coercion, result type, ordering and total logical
predicate charges follow the ordinary update.

For N rows, C columns and W distinct assigned columns, prepare the shape
in O(C) and locate a hit in O(log(N + 1)) comparisons, or O(1) for dense
keys. After binding and evaluation, installation costs O(C + NW) time
and O(C + NW) private space. Already shared payloads retain the same
ownership. A miss settles O(C) shape and lookup work with no copy of
any column contents. Recomputed summaries use the same extrema, NULL
domain and modular sum as the column builder. Durable publication uses
the existing bounded sparse row and ancestor paths and the same wire
bytes. Ordinary publication remains available when the durable
specialization does not admit the shape.

Verify hit, reversed operands, NULL and empty ranges, sparse keys,
earlier private writes, predicates and key-changing fallback, simultaneous
assignments, constraints and competing errors, last-write publication,
rollback, disjoint rebase, older pinned readers, summarized queries,
stable RowIds, descriptor prefix and exact V3 reopen.
