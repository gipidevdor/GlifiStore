# V3 exact-hit row version validation

- Refinement of GFS-TX-001, GFS-TX-TABLE-001 and GFS-FINAL-PAGED-HTAP-001.
- Composition [table dependencies](concurrent-table-writers.md), [private SQL](v3-private-paged-sql.md), [sparse edits](v3-sparse-transaction-write-set.md) and [concurrent preparation](v3-concurrent-private-preparation.md).

The existing table dependency remains the default. A writing transaction
can refine its dependency on one table when every admitted database
observation in its history was a successfully prepared, exact-hit sparse
primary equality UPDATE with unchanged key and fixed-width BIGINT schema.
A failed database-dependent statement, SELECT, miss, interval, INSERT, DELETE, consolidation,
ordinary staging route or observation of another table closes the admission
for that transaction. A syntax rejection before database observation retains its prior admission.
The first implementation caps the write set at the
existing 64-row sparse batch publication bound. Previously checked private
edits may update the same row repeatedly.

## Identity and transitions

The checked row-directory entry and record/segment witness track a stable
RowId and its last logical record version. Incremental UPDATE assigns the
new generation to a replaced record. A full rebuild can assign a newer
version to unchanged records, causing conservative conflicts when the
logical revision changed. In that case a version
and identity compared across retained epochs are valid only with exact
table and schema identity, an unchanged primary-index root, unchanged
row count and high-water, and unchanged consolidation placement. The
row-directory root must have changed, retaining the existing conflict
outcome for a metadata-only or all-miss revision. A
matching version must also agree on the decoded row's complete values.
These guards preserve key membership, encounter rank and predicate work.
The original retained epoch and its checked file owner remain live.
The [logical table revision refinement](v3-logical-table-revisions.md)
also admits exact-hit rebase across a checked pure placement transition.
Unchanged logical revision, exact schema, row count and high water, and
matching selected RowIds and full values establish the same logical
predicate domain even if row versions and physical references changed.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Active transaction, statement starts | Disable row admission before any potential database observation. | Ordinary table dependency on failure. |
| Successful exact-hit sparse UPDATE, prior admission open | Retain private net edit; restore row admission. | Only one table and bounded exact-hit keys may use the finer check. |
| Commit against unchanged or table-compatible catalog | Existing plan and admission. | Ordinary result. |
| Commit against changed table, row admission open and guard satisfied | Against the original and current retained epochs, check each edited key, RowId, version, values, immutable index and table descriptors. | A missing or changed row conflicts; a reached I/O or corruption failure preserves the active transaction before arm. |
| All row witnesses match | Construct a private overlay owning the latest checkpoint and the existing bounded replacement values. Bind a new sparse plan witness to the current descriptor. Apply the existing merged catalog limit, path-copy or ordinary reconstruction. | No stale row, table layout or unrelated table is overwritten. |
| Guard fails or no matching admission | Existing table conflict. | Rollback and terminal conflict. |
| Physical preparation and publication | Existing serialized writer authority and checked before-arm plan. | Existing success, active rejection or terminal indeterminate outcome. |

A selected row version change followed by a change back to its original
value fails the version check. The same row's unmodified position can remain
valid after unrelated path copies, independent of containing page birth.
Rows absent at statement time and predicate ranges stay under table
validation, preserving absence and phantom conflicts. The current protocol
has no row-version tombstone retention requirement beyond its retained
root lifetime. The table revision remains the guard for general operations.

For K selected keys, bounded by 64, validation takes O(K) checked primary
lookups on each epoch, with index and directory heights logarithmic in
their checked extents, plus O(K C) cell comparisons and copied replacement
cells for C <= 32 columns. It retains O(K C) private new data and O(K)
map nodes. Unsupported placement in the ordinary publication strategy can
still take O(N C) reconstruction and the existing catalog I/O bound; the
rebased owner supplies the latest rows. No retries, extra persistent
metadata, new authority or durability relaxation are introduced.

Verify identical-snapshot disjoint exact-hit updates (including repeated
edits), same-key conflict, change-and-revert, coarse failed/miss/SELECT
observation, a changed row set and pinned old read. Verify live and reopened
values, rollback, exact outcome on failed validation and fault cuts under
the existing commit protocol. The admitted profile improves granularity for
these updates while general row/absence/range validation remains separate.
