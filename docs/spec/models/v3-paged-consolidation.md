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

For `R` live rows and `C` columns in a selected table, the fixed-width
scratch retains `R × (8 + 8C)` bytes. Its final offset and each transfer
are checked. Native temporary memory consists of bounded cursor pages, a
physical segment group, and bounded WAL staging. Stage one typed input
row per checked live locator, load each group in ordinal order, and avoid
full row or full column owners. The output's already-known geometry costs
linear work in the input and emitted bytes. Existing unary index probes
also charge the checked height of each lookup. The directory pass reads
only the stored identities. Scratch (640 MiB across selected tables)
and writer limits apply before publication.

Verify equal query results, stable identities, retained index and schema
roots, exact placement decision and a no-op retry. Exercise catalog-wide
publication, a changed table conflict, disjoint writer merge, retained
snapshots, checked staging errors, native WAL failure and reopen. Measure
latency and peak memory against the ordinary route before enabling a
default. General column types, incremental multi-segment placement and
background scheduling remain separate obligations.
