# Paged durable CREATE TABLE

- Status **[I]** for the admitted autocommit profile
- Requirements `GFS-FINAL-PAGED-HTAP-001`, `GFS-REFERENCE-WIDE-001` and `GFS-TX-001`
- Decision [ADR 0063](../../adr/0063-v3-paged-create.md)
- Composition [catalog accounting](v3-paged-catalog-accounting.md),
  [catalog identity](v3-catalog-identity.md) and [V3 publication](v3-public-sql-publication.md)

## Authority and state

A durable autocommit request may prepare one empty table under the
serialized file's registered current epoch. The checked catalog extent and duplicate
name evidence belong to that same file and anchor. The SQL preparer owns
one new schema. It validates parameters and schema clauses in the ordinary
CREATE order without acquiring or retaining existing rows.

The private writer rechecks the anchor and selected name. Existing name
entries retain their exact TableIds, descriptors and schema references.
The new TableId is one greater than the checked catalog high-water mark.
Its schema version is one, its revision is the proposed generation and its
row high water is zero. Unary and compound constraints are recorded in the
schema. Empty tables have no row directory, index or segment.

## Guarded transitions and outcomes

| State and event | Guard and action | Successor and outcome |
| --- | --- | --- |
| Healthy, request CREATE | Verify old catalog authority. Validate parameters, duplicate name, table and column limits, storage, typed declarations and key shape in the ordinary order. Charge the exact canonical schema and both empty row counters. | An owned empty table or the ordinary logical error. |
| Preparing, allocate | Require the same file and exact root. Reserve the next TableId only in the candidate. Prepare the checked schema, descriptor, name tree, identity root and RootSet through normal V3 allocation. | Bounded private after-images. Failure preserves the durable catalog and identity counter. |
| Prepared, arm | Validate the candidate through the ordinary V3 WAL. | Existing indeterminate and replay transitions apply. |
| Acknowledged | The admitted durable anchor pair selects the new root and WAL retirement has completed. | Publish the new schema, name and TableId together. Existing snapshots retain their earlier catalog. |

The new schema consumes canonical logical bytes and adds zero cells or
rows. A caller rebasing exact accounting after acknowledgement inserts a
zero-row entry and adds the schema charge to each affected catalog-order
byte suffix. TableId allocation is monotone independently from catalog
name order. An unsupported optional old-catalog proof falls back to the
ordinary transaction. A definite preparation rejection or rollback
leaves the visible counter untouched.

## Bounds and witnesses

One prepared schema is bounded by the existing table, column, text and
byte limits. Planning borrows checked existing metadata and rewrites the
bounded name tree. It retains no old row owners and requests normal
private page staging for large schemas. Logical and physical admission
remain independent before publication.

Verify duplicate and parameter diagnostic precedence, every admitted
key shape on an empty table, table identifier monotonicity and rollover,
exact retained schema and descriptor references, byte accounting at the
limit, reopen, stale-plan rejection and the one durable commit authority.
