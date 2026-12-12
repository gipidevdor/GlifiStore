# V3 SQL point update

- Status [I] implemented and locally exercised.
- Requirement GFS-FINAL-PAGED-HTAP-001.
- Decision [ADR 0048](../../adr/0048-v3-sql-cutover.md).
- Composition [SQL publication](v3-sql-catalog-publication.md),
  [row replacement](v3-row-update.md) and [catalog row revision](paged-catalog-row-revision.md).
- Evidence [native V3 storage comparison](../../../engineering/evidence/native-v3-storage-gaps-local-2026-12-12/README.md).

The general typed catalog publication remains the reference. Its SQL
binding, logical work, ordered evaluation, diagnostics and detached
statement state are shared. The sparse publication can use only a
first and sole successful write that the existing memory point evaluator
proved affects one row through a unary BIGINT primary-key equality.
The evaluator already excluded assignments to the indexed column.
A later successful write discards the original single-write observation.
Reads, failed statements, rollback and transaction conflict retain their
existing contracts.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Private checked edit of one row | Save its visible ordinal in the immutable base table. Hold the original catalog and resulting candidate separately. | One private replacement witness. |
| Commit admits table revision and ordinary limits | Require unchanged RowId, key, nonconsolidated placement and at most 32 columns. Check the original and new typed records fit the inline lane. | Ready for sparse preparation, or ordinary V3 preparation before file traversal for other admitted shapes. |
| Healthy file under the writer mutex | Resolve the named V3 table, unary index, directory and exact row. Compare its checked RowId and every typed value with the immutable SQL witness. Floating point bits retain their exact representation. | Same current binding and checked row version, or a terminal error before WAL arm. |
| Private matching witness | Use the checked path heights to reserve contiguous successor frames. Write one row page and copy its directory and catalog paths. Carry over the old schema, index, unaffected siblings and RowId counter. | One private V3 commit plan. |
| Publish | Use the existing WAL and acknowledgment before publishing the SQL catalog. | Old and new snapshots remain consistent, with the established definite-rejection and indeterminate outcomes. |

Point binding reads the old index and checks the exact row bytes. The
directory and name-path planners then copy their own checked branches
and recheck the selected row version and descriptor reference before
emitting after-images. An unrelated table may commit in between SQL
staging and publication. Existing table revision checks bind the
observation to the current catalog in that case. Durable corruption or
I/O failures after specialization has been admitted propagate without
starting the general rewrite. Oversized streams or overflow cells use
ordinary publication. No record or index page is overwritten in place.

Let N, K and D be the checked catalog, index and row-directory heights,
F the bounded bytes read or emitted per page, C the schema bytes and R
the admitted bytes of one logical row. The private file plan takes
O((N + K + D + 1)F + C + R) work, apart from variable catalog name
comparison bytes, and emits O(N + D + 1) frames. It retains O(C + R)
schema and row bytes, the existing ancestry and codec work space and the
private output frames. It visits no survivor rows or keys. The indexed
witness uses the 65,536 page-read charge, which covers comparisons among
up to 128 bounded schema-backed catalog names in the admitted SQL catalog.
The copying planners traverse the corresponding checked name and row paths.
The unqualified shape
check reads only the matched row before ordinary preparation. Logical
statement charges, reader generations and the protected old outcome are
independent of this physical strategy.

Required witnesses cover exact page counts and unchanged index references,
type and old-row mismatches without durable mutation, multiple writes choosing
general publication, pinned old readers, reopen, conflict and disjoint
rebase, and signed zero or string values that retain their exact encodings.

## Fully consolidated dense row

- Status [P] local native verification pending.

The [immutable dense column owner](consolidated-bigint-point-update.md)
can also supply the two record witnesses. Its admission requires an
ordered unary BIGINT key, no delta rows, at most 32 non-null BIGINT
columns and a checked inline replacement. The original and successor
segments have the same schema, row count and stable RowId sequence.
Each assigned column has its own detached owner.

Collect the two row witnesses in schema order from the corresponding
immutable columns. Encode them through the same direct BIGINT row
codec that the ordinary delta path uses. The old durable descriptor's
consolidated prefix must exactly equal the admitted base row count.
The row revision changes the record pointer and copies its directory
path. It retains the primary index, schema and consolidated prefix, so
reopen restores the same placement with one changed record. No new
wire field or recovery path is required.

Ordinary V3 publication continues for mixed base and delta ownership,
non-dense shapes and unqualified writes. A wrong durable prefix, key,
RowId or old record remains a corruption result after specialization
is admitted. The file-planning staging area adds two bounded row loans
materialized as at most 32 signed lanes each. Column copy and exact
summary cost belong to the memory transition, independently of page
frame construction. Verify the retained base layout through private
reads and reopened values, with the old reader still pinned during
publication.
