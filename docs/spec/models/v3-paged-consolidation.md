# Paged consolidation of durable BIGINT tables

- Status **[I]** for the opt-in profile
- Requirements `GFS-FINAL-PAGED-HTAP-001` and `GFS-TX-001`
- Decision [ADR 0061](../../adr/0061-v3-paged-consolidation.md)
- Composition [V3 column segments](v3-durable-column-segments.md),
  [commit staging](v3-private-commit-staging.md), [root ownership](v3-file-root-ownership.md)
  and [concurrent table writers](concurrent-table-writers.md)

## Authority and state

The database owner retains the V3 epoch from which it reads the catalog,
schema and live row identities. The resident and paged preparation routes
share the column placement rule. The paged route admits only non-ROW tables
with nonempty durable deltas, a dense live RowId sequence, at least 256
rows and at most 32 all-BIGINT NOT NULL columns. If any table requiring
placement falls outside that profile, the existing catalog-wide operation
retains authority. An empty eligible set keeps the existing no-op behavior.
Activation is opt-in until native end-to-end equivalence and performance
evidence supports changing the default.

Each selected table owns private checked scratch with stable RowIds and
typed values in increasing RowId order. The checked catalog scan verifies
the selection and the existing unary indexes. Scratch has no durable identity,
PageRef, birth, or authority to write the database. It borrows no published
view after preparation. Every staged row is complete before it counts
towards the private extent. After preparation, a bounded group is loaded
once and supplied to the canonical column writer in its checked witness
and column order. The scratch owner releases its file after acknowledgement
or rejection.

## Guarded transitions and outcomes

| State and event | Guard and action | Successor and outcome |
| --- | --- | --- |
| Healthy, request consolidation | Pin the exact catalog epoch and admit the complete requested operation. Check table schema, typed layout, count and scratch limits before reserving work. | Admission delegates unsupported shapes to the ordinary route. Rejection alters no durable bytes. |
| Preparing, scan selected tables | Traverse checked live RowIds and values under the retained base. Store the exact signed BIGINT cells and stable RowIds with private bounds. | A complete private plan, or failure with no published change. |
| Prepared, concurrent commit | The owner releases serialization between planning and publish. Other independently admitted commits can advance the catalog. | Keep the private scratch and its original table witnesses. |
| Publish | Check each selected table's identity, revision and schema on the current catalog. Rebase unchanged tables against that catalog. Bind final physical coordinates only now. | Same-table change rejects with conflict. An unrelated commit is preserved. |
| Encode candidate | Rebuild one canonical segment and dense live row directory per selected table, using identical new versions in the directory and witness pages. Preserve schema, key state, stable RowIds and allocation counters. Reuse untouched descriptor branches. | One private successor covers the entire request. No allocation or I/O failure before arm changes main or WAL. |
| Armed and committed | The ordinary V3 WAL and anchor sequence publishes that exact plan in one generation. | On acknowledgement, a newly acquired epoch sees all placement changes. A previously acquired epoch retains its former typed graph. A post-arm I/O error is indeterminate. |

## Bounds and refinement obligations

A verified extent that belongs to the file and matches the exact retained
anchor can provide the existing row counts and unary index coverage. First
match the complete table identity sequence against the retained descriptors.
The checked route delegates any catalog with a compound key to the ordinary
consolidation reader. For each selected table, require live count equal to its
RowId high water. Prepare selected tables in catalog order. The checked cursor
still verifies each reached page, row locator, typed cell and dense identity,
but stages its nonnullable BIGINT lanes directly. Old index pages and unchanged
table rows need no second read under the already verified owner. A closed owner
or a stale or unavailable proof cannot supply these facts. Staging failures in
the selected input still reject in encounter order before publication.

After acknowledgement, the existing canonical extent can transfer to the
successor anchor if it matched the publication plan's immediate predecessor.
Both identity order and logical rows, types and cell extents are invariant
under placement. The current predecessor may include a disjoint intervening
change. Neither the old proof retained during staging nor a predecessor proof
that failed to match can be retagged. A failed or indeterminate publication
does not transfer the proof.

For the opt-in route with multiple participants, at least eight nonnullable
columns and four complete groups, the writer can prepare one group's column
payloads concurrently. The serialized caller admits the destination of the
first column and checks the full group's scratch before exposing it as
immutable typed lanes. Workers borrow these lanes and own disjoint payload
and outcome slots. Each uses the existing scalar tile codec. The caller
observes each outcome at that column's ordinary append step, in canonical
group and column order. Page references, checksums over final page images,
WAL staging and all file I/O remain serialized. An unavailable batch or
allocation for the optional buffers uses the ordinary encoder. After a
batch returns, all workers have acknowledged completion before the source
or output buffers can be reused.

The parallel strategy retains at most one group of 1,792 rows by 32 typed
columns plus 32 bounded page payloads, less than 1 MiB beyond the ordinary
staging buffers. A short group uses the scalar writer. The serialized
appender emits the same bytes and settles preceding private transfers even
when a later prepared payload has failed. Verify identical durable bytes
for one and several participants and qualify end-to-end before expanding
the default profile.

For `R` live rows and `C` columns in a selected table, the fixed-width
scratch retains `R × (8 + 8C)` bytes. Its final offset and each transfer
are checked. Native temporary memory consists of bounded cursor pages, a
physical segment group, and bounded WAL staging. Stage one typed input
row per checked live locator, load each group in ordinal order, and avoid
full row or full column owners. The output's already-known geometry costs
linear work in the input and emitted bytes. Existing unary index probes
also charge the checked height of each lookup when no exact proof is reused.
The directory pass reads
only the stored identities. Scratch (640 MiB across selected tables)
and writer limits apply before publication.

Verify equal query results, stable identities, retained index and schema
roots, exact placement decision and a no-op retry. Exercise catalog-wide
publication, a changed table conflict, disjoint writer merge, retained
snapshots, checked staging errors, native WAL failure and reopen. Measure
latency and peak memory against the ordinary route before enabling a
default. General column types, incremental multi-segment placement and
background scheduling remain separate obligations.
