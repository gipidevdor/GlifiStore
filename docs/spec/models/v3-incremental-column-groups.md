# V3 incremental column-group placement

- Status [I], locally verified in the explicitly enabled prepared profile.
- Requirements `GFS-FINAL-PAGED-HTAP-001`, `GFS-STORAGE-001`, `GFS-TX-001`.
- Decisions [ADR 0088](../../adr/0088-v3-incremental-column-groups.md)
  and [ADR 0096](../../adr/0096-v3-mixed-coordinate-consolidation.md).
- Composition [paged consolidation](v3-paged-consolidation.md), [durable segments](v3-durable-column-segments.md), [logical revisions](v3-logical-table-revisions.md), [root epochs](v3-root-epochs.md) and [sparse path copy](v3-sparse-transaction-write-set.md).

## Authority and admission

An explicit prepared consolidation of a registered file epoch may preserve
already installed column groups. The optional prepared mode retains its
existing catalog-wide request and ordinary fallback. The incremental refinement
requires an exact catalog extent admitted for that epoch, absence of compound
primary keys in the request, an existing segment, an admitted fixed-coordinate
schema of at most 32 columns and a checked dense live RowId sequence `1..R`.
The nonnullable BIGINT case retains its native scratch and worker preparation.
The [typed coordinate extension](#fixed-coordinate-and-nullable-extension)
defines the additional schema and validity contract. The segment's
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
An already fully placed, clean table is left unchanged. Tombstones, row rank
changes, partial group relocation policies, adaptive scheduling and background
publication retain separate admission obligations.
The existing sparse SQL point UPDATE admission requires a fully placed
prefix for segment-backed rows. A subsequent bounded structural append can
retain the earlier overlay and the old manifest. Mixed-prefix UPDATEs
without that proof may demote the segment through ordinary mutation. This
separate mutation-admission limit is unchanged by the placement refinement.

## Fixed-coordinate and nullable extension

The [typed coordinate segment contract](v3-typed-coordinate-segments.md) and
[ADR 0096](../../adr/0096-v3-mixed-coordinate-consolidation.md) extend prepared
consolidation to the existing nullable BIGINT and mixed fixed-coordinate
column segment schemas. DECIMAL coefficient/scale, temporal precision and
interval qualifiers use the checked existing coordinate codecs. TEXT, REAL and
unsupported geometries retain ordinary staging. The current mutation authority
can retain an existing typed segment prefix across an accepted append; the
subsequent explicit consolidation can preserve unchanged groups of that actual
predecessor. A mixed UPDATE may demote the segment under ordinary mutation.
No additional mixed DML admission is implied.

| State and guard | Action | Result |
| --- | --- | --- |
| Exact prepared schema and dense RowIds eligible; immutable source pinned | Admit scratch bytes for the exact dimensions before opening private staging. Use the existing dense BIGINT stage for its complete nonnullable profile; otherwise choose signed coordinate-and-validity staging. | One private full placement or exact dirty-group plan under the existing catalog-wide guard. |
| Complete checked row in a full or dirty group | Check the actual typed alternative and declared modifiers in column order. Stage the signed coordinate for every present cell, zero for absence, and one 64-bit per-row validity word for the up-to-32 columns. In a dirty group stage the original checked row version. | Exact private values and NULL distinctions. All absent coordinates and unused validity bits are zero. |
| Clean retained group row | Bind the coordinate-schema admission once to the immutable cursor owner. Resolve the exact locator and original segment witness. In column order verify the complete reached typed tile and domain. Charge the row's exact canonical cell bytes from its checked validity. | No owning row reconstruction or scratch write for a clean row. An unexpected row-record locator rejects before using its data. |
| Complete group staged | Write the existing column-major coordinate stream and validity words with explicit little-endian codecs and a complete extent CRC. During emission verify the scratch extent and CRC before exposing any cells. | Reproducible private coordinate stream or definite pre-arm failure. |
| Group encoder reads a tile | Restore each column's tile validity from the staged per-row masks, checking canonical unused bits, absent zero coordinates and nonnullable presence. Invoke the ordinary typed group encoder and its exact domain checks. Parallel group workers retain the nonnullable BIGINT-only guard. | Canonical mode-3 groups or existing BIGINT segment modes and exact unchanged witness/carrier geometry. |

For `C <= 32`, one coordinate-mode row uses `8(C+2)` private bytes including
its identity or version and validity word, compared with the dense BIGINT
stage's `8(C+1)`. A complete initial stage uses at most `8 R (C+2)` bytes
and one bounded group of at most `1,792` rows in working memory. An incremental
stage for `D <= 8` dirty groups allocates at most `8 D · 1,792 · (C+2)`
bytes; shorter final groups write only their actual body. The canonical
catalog footprint, page preflight and existing scratch quota remain independent
bounds. Equality of scratch CRC and exact checked private ownership precede every
emission callback. Every reached clean tile still checks its complete typed
domain, including later lanes, before any retained reference is reused. The
typed scratch introduces no persistent representation, identity or authority.

## Necessary dirty suffix before discovery [I]

After checking the exact manifest let S be its row count, R the requested
dense successor count and G the fixed group height. When R > S, every
admitted coordinate in [S, R) must have a live record locator. A segment
locator cannot represent these ordinals under the checked prior extent.
Thus at least `1 + floor((R - 1) / G) - floor(S / G)` distinct groups must
change, including the extended partial group. Compare the difference to
the remaining catalog-wide allowance before adding one. R > S proves
both subtractions safe. If this lower bound exceeds the allowance or the
necessary rewrite geometry is unavailable, decline speculative discovery
and apply ordinary full staging. A decline spends no group credits.

The guard can only decline. For R = S, inspect the entire directory even
when no groups remain. A record overlay can occupy any previous ordinal.
Retain all cursor checks for an undecided shape, including descriptor
binding, page and locator budgets, live order, path and coordinate checks.
The native directory reader verifies each page envelope once under its
registered epoch and opens the body under its table owner. The ordinary
staging path remains authoritative for reached errors.

After manifest admission this decline costs O(1) work, space and no
directory I/O. It avoids up to O(R) locator inspections before the full
stage. Other shapes retain their existing traversal and overlay bounds.
Verify exact and partial group boundaries, exhausted shared credit,
incompatible geometry, a dirty overlay inside a fully placed prefix and
ordinary staging of every declined suffix.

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
and bounded private file bytes `D*1792*(C+1)*8` for dense BIGINT or
`D*1792*(C+2)*8` with typed validity. The existing canonical row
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

## Mixed-coordinate native verification

The [December 23 campaign](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/mixed-results.md)
retains three paired Release arm64 observations for each of four shapes
against the immediately preceding source. Both arms enable the optional
paged consolidation and ordinary durability. The measured boundary starts
after a 32-row append to an eight-column mixed-coordinate segment, including
nullable BOOLEAN, DECIMAL and an entirely NULL BIGINT. A reopened cursor
checks all cells and stable identities, and the independent predecessor
and successor locator walks check row versions, logical revisions, exact
index and group PageRefs.

| Final rows | Median consolidation prior / candidate (ms) | Appended pages prior / candidate | Clean groups retained |
| ---: | ---: | ---: | ---: |
| 7,199, geometry-crossing full rebuild | 22.839 / 15.911 | 43 / 43 | 0 / 3 |
| 10,000 | 24.856 / 14.483 | 55 / 10 | 5 / 5 |
| 100,000 | 153.828 / 36.807 | 488 / 11 | 55 / 55 |
| 1,000,000 | 1,350.034 / 247.518 | 4,838 / 11 | 558 / 558 |

At one million rows the incremental operation retains every original row
version. The process-attributed writes decrease from 302.516 to 0.238 MiB.
Peak RSS increases from 14.672 to 17.031 MiB and includes setup. The benchmark
begins after the ordinary mixed append, whose replacement cost remains a
separate optimization obligation. Dedicated native tests also check nullable
BIGINT-only geometry, exact canonical bytes, later corrupt typed coordinates,
private and home write cuts, rebase or conflict after preparation, reopen and
old pinned snapshots. Variable-width and approximate column storage,
general mixed UPDATE placement, adaptive consolidation and physical
power-loss qualification remain open.
