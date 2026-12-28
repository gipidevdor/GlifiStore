# Paged consolidation of durable tables

- Status **[I]** for the opt-in fixed-coordinate profile and the retained row-backed placement
- Requirements `GFS-FINAL-PAGED-HTAP-001` and `GFS-TX-001`
- Decisions [ADR 0061](../../adr/0061-v3-paged-consolidation.md),
  [ADR 0076](../../adr/0076-v3-retained-row-placement.md) and
  [ADR 0096](../../adr/0096-v3-mixed-coordinate-consolidation.md)
- Composition [V3 column segments](v3-durable-column-segments.md),
  [commit staging](v3-private-commit-staging.md), [root ownership](v3-file-root-ownership.md)
  and [concurrent table writers](concurrent-table-writers.md)

## Opt-in coordinate preparation authority and state

The database owner retains the V3 epoch from which it reads the catalog,
schema and live row identities. The resident and paged preparation routes
share the column placement rule. The paged route admits only non-ROW tables
with nonempty durable deltas (including live record overlays in a complete
manifest prefix), a dense live RowId sequence, at least 256
rows and at most 32 columns of an admitted
[fixed-coordinate schema](v3-typed-coordinate-segments.md). This includes
nullable BIGINT, BOOLEAN, DATE, DECIMAL and exact temporal and interval
types. If any table requiring placement falls outside that profile, the existing catalog-wide operation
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

## Private extents and checked index paths [I]

Admission assigns each selected table a half-open interval in selection order
before it enters staging. Use the existing full geometry or dirty group count
times the full group stride, including the last partial group's padding. The
cumulative end must fit the 640 MiB budget before advancing. On the first
selected table open one private unlinked file in the heap-owned plan. Every
later stage borrows that same owner with its own immutable base and extent.
A local offset beyond the extent or a transfer longer than the remaining bytes
rejects before translation. An empty selection never opens a file. No read
of padding is authorized by the interval alone. Check each checksum against
the same logical group and exact payload as before. All reads finish before
the plan releases its file, including on conflict, scratch failure or retry.
A moved plan retains its owner. No staged offset is a durable reference.

When the exact extent is unavailable, the private full row visitor borrows
the serialized native file through the [checked index census](v3-catalog-census-reuse.md).
Keep ordinary row materialization, visits, key-to-RowId equality, work
charges, first error and final anchor guard. Reuse an inline path only for
that scan and table. Exact coverage may replace the final walk with its
logical charge. A gap or inversion keeps the independent walk. The visitor
still receives each full row. An exact catalog extent continues to authorize
only its existing selected cursors. No callback page reader shares this proof.

For S selected tables scratch setup uses one file and O(S) windows. Data
bytes and group I/O remain bounded by the admitted geometry. At index height
H a run of R exact adjacent lookups within one leaf needs a single descent
and O(R) slot checks, with O(H) frames. Crossing L leaves adds at most
O(L H) ordinary descent work. In arbitrary order the bound remains O(R H)
plus the full index walk if required. The catalog writer tests compare
ordinary and extent-backed plans, including multiple owners and late conflicts.

## Ordered selection and revalidation [I]

The checked catalog name walk emits unique names in strictly increasing
order, including resolved overflow names. Preparation only filters this
sequence. Both the ordinary row visitor and the selected plan therefore
advance in catalog order, independently of numeric table IDs. Start with
the first selected descriptor. Only its matching ID opens scratch and
advances the selection. Finish the active stage before visiting another
table. A failed scan discards private state.

At publication walk the current catalog once in selected name order,
skipping smaller names. Exhaustion, a larger name or a different full
descriptor rejects the plan as a conflict before WAL admission or image
construction. This pass proves the selection is a subsequence even after
unrelated catalog edits. Replay from the beginning against the same immutable
metadata, retaining unselected names and consuming exactly one stage on
equality. Preserve the ordinary first writer failure and all publication
boundaries. No iterator outlives the borrowed plan or catalog.

For T current tables and S selected tables, matching takes O(T + S)
comparisons per pass, O(1) auxiliary space and no extra I/O. Each current
name is inspected at most once per pass, so long common prefixes cost at
most the total current name bytes plus O(T + S), even on a late conflict.
The visitor uses at most one ID comparison per table. Emitting T entries
requires at least T visits. Row staging, metadata validation, retained names
and output pages retain their separate costs. The catalog writer tests
compare checked and ordinary images and exercise interleaving and conflicts.

## Guarded transitions and outcomes

| State and event | Guard and action | Successor and outcome |
| --- | --- | --- |
| Healthy, request consolidation | Pin the exact catalog epoch and admit the complete requested operation. Check table schema, typed layout, count and scratch limits before reserving work. | Admission delegates unsupported shapes to the ordinary route. Rejection alters no durable bytes. |
| Preparing, scan selected tables | Traverse checked live RowIds and values under the retained base. Store exact signed coordinates and stable RowIds with private bounds, including the canonical validity word for nullable or mixed schemas. | A complete private plan, or failure with no published change. |
| Prepared, concurrent commit | The owner releases serialization between planning and publish. Other independently admitted commits can advance the catalog. | Keep the private scratch and its original table witnesses. |
| Publish | Check each selected table's identity, revision and schema on the current catalog. Rebase unchanged tables against that catalog. Bind final physical coordinates only now. | Same-table change rejects with conflict. An unrelated commit is preserved. |
| Encode candidate | For a full stage rebuild one canonical segment and dense live row directory per selected table, using identical new versions in the directory and witness pages. For an admitted incremental stage retain unchanged segment coordinates and exact original row versions. Preserve schema, key state, stable RowIds and allocation counters. Reuse untouched descriptor branches. | One private successor covers the entire request. No allocation or I/O failure before arm changes main or WAL. |
| Armed and committed | The ordinary V3 WAL and anchor sequence publishes that exact plan in one generation. | On acknowledgement, a newly acquired epoch sees all placement changes. A previously acquired epoch retains its former typed graph. A post-arm I/O error is indeterminate. |

## Bounds and refinement obligations

A verified extent that belongs to the file and matches the exact retained
anchor can provide the existing row counts and unary index coverage. First
match the complete table identity sequence against the retained descriptors.
The checked route delegates any catalog with a compound key to the ordinary
consolidation reader. For each selected table, require live count equal to its
RowId high water. Prepare selected tables in catalog order. The checked cursor
still verifies each reached page, row locator, typed cell and dense identity,
and stages nonnullable BIGINT lanes directly or checked fixed-coordinate
values with canonical validity. Old index pages and unchanged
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
BIGINT columns and four complete groups, the writer can prepare one group's column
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
scratch retains `R × (8 + 8C)` bytes for dense BIGINT or
`R × (16 + 8C)` for the coordinate-and-validity stage. Its final offset and each transfer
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
default. Variable-width and approximate column types, incremental multi-segment placement and
background scheduling remain separate obligations.

[ADR 0088](../../adr/0088-v3-incremental-column-groups.md) adds an incremental
group rewrite inside this optional prepared mode. An existing segment with an
exact checked dense RowId extent and admitted fixed-coordinate schema retains unchanged physical groups and
qualified directory refs under its original segment identity. The bounded
dirty-group path preserves row versions and index authority, verifies the
reached clean tiles and writes only the dirty groups and edited locator
paths. See the [incremental placement model](v3-incremental-column-groups.md)
for its warm-owner, geometry, bounded group and fallback contracts,
including the possible second directory walk after a declined plan.
General
multi-segment placement and adaptive scheduling remain separate obligations.

## Retained row-backed placement

[ADR 0076](../../adr/0076-v3-retained-row-placement.md) refines the default
private catalog route for a non-ROW table whose physical placement is
already row-backed. Its checked descriptor has no segment manifest,
its live count is positive and larger than its consolidated prefix, and
the same deterministic segment placement rule for its exact schema and
live count selects row records. This includes mixed TEXT tables. The
existing row-directory, row-slot, overflow and index graph remains the
physical representation of the entire table.

| State and guard | Action | Result |
| --- | --- | --- |
| Capture exact current epoch | Read the existing checkpoint metadata and its exact owned extent. If no reusable writer-owned proof exists, perform the ordinary complete checked catalog measurement and compound-key verification. Verify table identity order and checked row count against the captured schema and descriptor. | Exact catalog capacity, live count, key and immutable source authority, or the original first failure. |
| Selected table, physical row-only placement | Bind the ordinary cursor schema and retain its exact registered epoch, unchanged predecessor descriptor and checkpoint live count. No private row or key staging is needed. | A placement witness with the same logical rows, stable identities, original row versions and catalog footprint. |
| Selected table needing physical relocation | Retain the ordinary complete row, key and column preparation. | The original segment or replacement plan. |
| Publish against latest epoch | Apply the existing observed-table dependency and complete catalog capacity checks. Validate the placement witness's exact native epoch owner, predecessor descriptor, schema, row count, high water, requested layout, null manifest and unchanged physical placement decision. | One admitted descriptor-only transition, or definite rejection. |
| Encode candidate | For each placement witness, emit one new descriptor with the successor revision and consolidated prefix equal to its complete live count. Retain all other descriptor references and every qualified data edge. Ordinary physical replacements in the same request are prepared normally. | One private combined catalog and root plan. |
| Commit or reject | Use the same V3 WAL, publication and retained-snapshot transitions. | Acknowledged logical placement, definite pre-arm failure or ordinary post-arm indeterminate outcome. |

The private pure-placement witness retains the preceding logical table
revision independently of the physical revision. Binding and storage
validation always use their exact physical owner. A previously metadata-only
placement may acquire an admitted typed coordinate segment at the next
explicit consolidation. See [logical revisions](v3-logical-table-revisions.md)
and [typed coordinate segments](v3-typed-coordinate-segments.md).

The witness can only be constructed by the private catalog owner after
the original checkpoint admission, while it retains the exact registered
epoch. A caller-provided row count or a numeric high water alone cannot
authorize the transition. A cold owner performs the same complete value
and key verification before it can retain any unchanged row-backed
placement. A reusable exact checkpoint belongs to the same immutable
physical source, so no additional read of rows or keys is required for
this logical placement. Its ordinary file and schema checks remain in
order. A later mutation of a selected table invalidates the descriptor
and table-revision witness; the existing dependency check rejects that
consolidation. A disjoint writer can advance the catalog and its extent
without changing the selected predecessor.

The table revision advances independently of its unchanged logical row
versions. Every retained row slot and directory location still matches
its original qualified page, identity and version. The consolidated
prefix is an existing logical descriptor field. The reader permits
row-backed locations in that prefix when no physical manifest is
present. Retaining those original row versions therefore preserves all
checked locators, primary-key comparisons and stable identities,
including gapped RowIds and tombstones. A new complete physical
segment, or a predecessor that already has a segment, requires the
ordinary checked replacement instead.

For `T` admitted row-backed selected tables, the placement-specific
preparation and durable images require O(T) descriptor and witness work
plus the original catalog metadata traversal, schema binding,
dependency/capacity checks and catalog tree publication. This is the
lower bound of one changed descriptor per selected table. The retained
checkpoint may need one complete value and key verification on a cold
owner. For R reached rows, C columns and B value bytes, the value scan
requires O(RC + B) decoding work plus checked page traversal. Unary key
verification retains the existing bounded tree traversal and key
comparison costs. Nonmonotone compound keys retain the existing
bounded materialization and comparison-order verification, including
full key bytes and O(R log R) comparisons in the affected tables.
No additional row materialization, key permutation, row/overflow/index
encoding or per-value I/O is needed once that proof exists. Witness
memory and additional descriptor output are O(T), bounded by the
existing table and frame limits. Non-admitted shapes incur constant
placement selection work after schema binding and then the original
replacement route, including the ordinary costs of physically
relocated tables in a mixed request. A repeated consolidation of a
completed prefix remains the original no-op.

Verify exact row-directory, index, schema, row and overflow references
and prior row versions, including gaps and binary external TEXT.
Exercise warm construction and cold reopen with malformed reached data,
mixed physical and row-backed tables in one generation, original pinned
epochs, repeated no-op, disjoint interleaving and selected-table
conflict, pre-arm rejection and after-arm redo. Measure load,
consolidation, extent, scan and RSS independently against the previous
physical replacement route.
