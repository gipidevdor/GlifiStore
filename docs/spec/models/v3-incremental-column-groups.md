# V3 incremental column-group placement

- Status [I], locally verified in the explicitly enabled prepared profile.
- Requirements `GFS-FINAL-PAGED-HTAP-001`, `GFS-STORAGE-001`, `GFS-TX-001`.
- Decision [ADR 0088](../../adr/0088-v3-incremental-column-groups.md).
- Composition [paged consolidation](v3-paged-consolidation.md), [durable segments](v3-durable-column-segments.md), [logical revisions](v3-logical-table-revisions.md), [root epochs](v3-root-epochs.md) and [sparse path copy](v3-sparse-transaction-write-set.md).

## Authority and admission

An explicit prepared consolidation of a registered file epoch may preserve
already installed column groups. The optional prepared mode retains its
existing catalog-wide request and ordinary fallback. The refinement requires
an exact catalog extent admitted for that epoch, absence of compound primary
keys in the request, an existing segment, a nonnullable BIGINT schema of at
most 32 columns and a checked dense live RowId sequence `1..R`. The segment's
owner triple (table, schema, segment identity) is stable through this transition.
Its qualified manifest, changed directory paths and changed group pages are
new immutable versions. Old manifests continue to refer to their old pages.
Consolidation preserves every logical cell, RowId, row version, index and
schema binding, catalog footprint, high water and logical table revision.
Only the table's physical revision and consolidated prefix can advance.

Old and new segment extents must have identical witness and adjacent-carrier
modes. Every new group and every extended partial group is dirty, and every
group containing a live row-record overlay is dirty. A retained group's
identities still occupy their original segment ordinals. Initial admission
caps the dirty groups at eight per complete request. Each has at most 1,792
rows. A checked dense shape admitting a complete new placement can take the
original full staged consolidation if the incremental extent, group count
or geometry is ineligible. Other catalog shapes retain the existing fallback.
An already fully placed, clean table is left unchanged. This first mode does
not generalize mixed coordinates, tombstones, row rank changes, partial group
relocation policies, adaptive scheduling or background publication.
The existing sparse SQL point UPDATE admission requires a fully placed
prefix for segment-backed rows. A subsequent bounded structural append can
retain the earlier overlay and the old manifest. Mixed-prefix UPDATEs
without that proof may demote the segment through ordinary mutation. This
separate mutation-admission limit is unchanged by the placement refinement.

## Guarded transitions

| State and guard | Action | Result |
| --- | --- | --- |
| Registered epoch and exact catalog proof | Check the selected predecessor, schema, dimension bounds and original manifest. Independently walk checked live locators in RowId order, verifying the dense identities, segment ordinal and exact overlay record locator/version, and collect a bounded sorted dirty group set. | Clean table, bounded dirty plan or the existing full path. The speculative directory pass alone cannot authorize skipped physical validation. |
| Incremental group staging | Traverse the ordinary checked table cursor in encounter order. For a clean group's segment row, check its exact witness and every reached nonnull BIGINT tile, using checked raw blocks in schema order and charging the ordinary row extent. The decoded lane values need not be reconstructed. For dirty groups use the ordinary complete dense decoder. Persist one private bounded group of row versions and column-major signed cells in scratch, with its exact size and CRC. Record the checked preceding record coordinates for overlay locators. | One private complete intent or the first reached failure, without main-file writes. If the optional metadata pass cannot establish its admission, the full cursor is authoritative for reached errors. |
| Prepared, other publication occurs | Retain the registered immutable epoch and private scratch; match the exact selected table descriptor against the latest anchor before emission. | Same-table conflict is definite. Disjoint intervening publication is retained. |
| Rewrite | Bind the old manifest and exact owner. For each directory subtree wholly outside dirty groups and with identical coordinate extent, resolve its qualified old root through checked edges and retain it. Rebuild only intersecting paths; retain clean terminal slots at the same coordinates. Encode all dirty witness and column pages through the ordinary group writer using staged row versions, checked dense identities and exact cells. Write a new manifest with the same segment identity and new extent. Replace only overlay row-record locators with matching segment locators, COW-copying the union of affected row directory paths. Verify the exact old location and version at each edit. | A fully private candidate graph with stable untouched refs and logical state. A malformed old coordinate, scratch corruption or resource failure rejects before arm. |
| Publish | Use the existing catalog/root staging, WAL or independently admitted COW publication and acknowledgement. Retain the predecessor extent proof only on exact successful placement. | One atomic successor, old immutable snapshots retained, ordinary indeterminate I/O and reopen semantics. |

## Bounds and verification obligations

For `R` dense rows, `C <= 32` and `D <= 8` dirty groups across the request,
metadata admission visits at most `R` checked live locators and their bounded
row-tree paths. A complete row cursor visits those `R` locators in order. It
validates reached old column pages and every visible witness, including the
raw checked tile semantics, without reconstructing unaffected values. This
retained scan serves the original reached-corruption contract. Dirty cell
reconstruction and encoding are `O(D*1792*C)` with a one-group scratch owner
and bounded private file bytes `D*1792*(C+1)*8`. The existing canonical row
and catalog limits remain authoritative. Changed overlay locator count `M`
is at most `D*1792`; its checked identity metadata and row directory path
union are bounded by `O(M*h)` node occupancy and tree height `h`. Segment
nodes retained or rebuilt derive from the checked radix coordinates and dirty
interval intersection, with `O((D*C+D)*H)` changed references and page images
bounded by the dirty terminal count and segment directory height `H`.
Repeated parent coordinates and partial tails preserve checked bounds and
canonical packing. All unchanged subtrees use their original qualified refs.
A failed fast-path shape admission may pay one metadata scan plus ordinary
full staging, whose existing total caps and order apply. There is no new
persistent dirty bitmap, schema, page format or second catalog authority.

Verify exact reused group/row/index/schema edges, stable versions and logical
revision, dirty overlays and appended suffix, partial and exact-group cuts,
repeated no-op, extent geometry fallback, corrupted reached clean tiles and
metadata, pinned old epochs, disjoint-table rebase, selected-table conflict,
pre-arm failures and recovery. Independently compare every logical row before
and after placement, including the unchanged table prefix. Measure actual
requested frames/bytes, preparation latency and peak RSS versus complete
staging on the prior source, including small and unsupported shapes. Native
verification does not establish physical power-loss qualification.
