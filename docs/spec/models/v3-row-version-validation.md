# V3 exact-hit row version validation [I]

- Refinement of GFS-TX-001, GFS-TX-TABLE-001 and GFS-FINAL-PAGED-HTAP-001.
- Composition [table dependencies](concurrent-table-writers.md), [private SQL](v3-private-paged-sql.md), [sparse edits](v3-sparse-transaction-write-set.md) and [concurrent preparation](v3-concurrent-private-preparation.md).

Table dependency validation remains the default. A history consisting exclusively
of successfully prepared sparse primary equality and admitted bounded interval
UPDATEs with immutable keys and fixed-width nonnullable BIGINT schema can refine
its dependency on each written table. The [bounded predicate refinement](v3-bounded-predicate-validation.md)
retains enumerated absences and successful range work. A failed database-dependent
statement, SELECT, unadmitted predicate, INSERT, unadmitted erasure, consolidation
or ordinary staging route closes that admission. The [bounded erasure refinement](v3-bounded-erasure-rebase.md) admits row-backed primary DELETE histories.
Syntax rejection before database observation retains its prior admission. Every
observed table must be a written table. The refinement admits at most 64 total
observed predicate keys across all tables; a row may be updated repeatedly.

## Identity and work

A checked row-directory entry and its record/segment witness identify the stable
RowId and last logical record version. Incremental UPDATE gives the replacement
record a fresh version. A full rebuild can assign newer versions to unchanged
records, producing conservative conflicts. A row is independent of other
membership and index changes when the original and latest checked table and
schema identity, selected key, RowId, version and complete values match. The
high-water must be monotone. For a changed logical revision require a changed
row-directory root and unchanged consolidation placement, preserving the
metadata-only/all-miss conflict outcome. The original owner is retained.

For an admitted equality statement, the predicate is total on the fixed-width
nonnullable key column and charges three visits per live row. Evaluation of the
replacement is confined to the selected row, the immutable schema and bound
parameters. A successful statement retains the maximum cardinality that would
fit after charging the actual replacement work (current live count plus the
remaining work divided by three, capped at the admitted row limit). Each table
retains the minimum of these bounds for its exact-hit history. Repeated edits to
a selected row reproduce the same sequence of private values in serial order.
Since the complete statement previously succeeded and the replacement's inputs
and work are unchanged, every new prefix fits when the complete work fits, even
if the encounter rank changed. No skipped predicate has an observable error.
This proof also covers variable-cost successful assignments; failed statements
never retain admission. Fixed-width replacements preserve the current catalog's
row/cell/byte extent, which is independently checked before publication.

The [logical table revision refinement](v3-logical-table-revisions.md) admits
pure placement changes under equal logical revision, unchanged count and
high-water, exact schema, selected RowIds and full values. This permits record
versions and physical references to change under an explicitly checked layout
transition. No such relaxation applies across a logical mutation.

## Transitions

| State and guard | Action | Outcome |
| --- | --- | --- |
| Active transaction, statement starts | Disable row admission before any possible database observation. | Ordinary dependencies on failure. |
| Successful exact-hit sparse UPDATE, prior admission open | Retain private net edit and successful work bound. Restore row admission. | Bounded exact-hit history. |
| Commit against table-compatible catalog | Existing validation and plan. | Ordinary result. |
| Commit against changed table, admitted history | Require all observations to have bounded exact-hit writes and every table's current count to fit its retained work bound. Check source ownership, schema, placement, high-water and every selected old/current key, RowId, version and value. | Missing/changed row or failed guard conflicts. A reached I/O or corruption error before arm retains the active transaction. |
| All witnesses match | Bind private replacement values to current descriptor, exact current count and footprint; discard rank witnesses whose source directory changed. Derive a single-point rank only from current dense identity or retained exact directory proof. Check merged catalog limits. | A sparse batch or ordinary reconstruction uses the latest source and preserves unrelated changes. |
| No admission or mismatch | Existing terminal table conflict. | Rollback. |
| Physical preparation and publication | Existing serialized writer authority and checked before-arm plan. | Success, active rejection or terminal indeterminate outcome. |

A selected row version change followed by a change back to its original value
fails the version check. Unselected insertions and deletions can change count,
rank and primary index identity without invalidating the proof. Qualified absences and bounded ranges follow the bounded predicate model;
other predicates retain table validation. The
protocol requires no tombstone retention beyond retained root lifetime. General
SQL and unsupported layouts retain conservative table-level dependencies.

For K <= 64 edited keys across T admitted tables, C <= 32 fixed-width columns,
M catalog tables, maximum name length L and H the aggregate checked lookup
height including catalog, schema, index and row coordinates, validation uses
O(T L log M + K H + K C) work at the format's fixed page size and fanout.
Each checked lookup reads its bounded path under the named owner. Checkpoint
admission may still incur the ordinary complete catalog census when its
checked extent is unavailable. The private overlay retains O(K C + T)
values and metadata and O(K) nodes. The merged sparse plan path-copies
only touched row-directory paths, retains all primary indexes and uses
the existing catalog-name tree work and extent. Ordinary fallback
reconstruction costs O(sum(N C)) and the existing catalog I/O bound for
the touched tables. No retries, new persistent metadata, new authority or
durability relaxation are introduced.

Verify disjoint exact-hit updates across membership/index modifications and
multiple tables, repeated edits, stable pinned snapshots, same-key conflict,
change-and-revert, miss/SELECT/failed observations, exceeded work bound,
metadata-only revision, and all before-arm/armed failure outcomes. Verify live
and reopened cell sequences and unchanged catalog quota accounting. The finer
proof covers exact-hit granularity and the separately bounded predicate
refinement; general unbounded predicate and SELECT dependency validation remain open.

The [local native paired campaign](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/multi-table-results.md)
measured the admitted two-table exact-hit profile at 10,000 and 100,000 rows
per table, with both one and eight writers and five repetitions. All 40 stale
candidate observations across the grouped COW and deferred checkpoint modes
completed 32 point updates without a retry. The corresponding preceding
profiles incurred 32 conflicts per observation under the same independent
membership mutations. The distinct stale multi-table correctness witness
also checks that replacement of a selected RowId conflicts the complete
transaction even when its key and value are restored.
