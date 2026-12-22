# Streamed V3 table replacement publication

- Status **[I]** for the prepared writer.
- Requirements GFS-FINAL-PAGED-HTAP-001, GFS-SQL-001 and GFS-TX-001.
- Decision [ADR 0065](../../adr/0065-v3-streamed-table-replacement.md).
- Composition [checked rows](v3-paged-table-read.md),
  [catalog accounting](v3-paged-catalog-accounting.md),
  [private WAL stages](v3-private-commit-staging.md), and
  [file authority](v3-file-root-ownership.md).

The caller owns immutable typed successor rows and their exact catalog
admission, including ordered SQL errors, geometry, canonical bytes and
tuple uniqueness. It verifies dependencies against the current epoch
under the write authority. It then lends a sorted list of changed
tables. An ordinary replacement's row callback returns the same owning typed row and stable
RowId for every read of its ordinal. A unary key callback supplies the
same row ordinals in strictly increasing canonical key order. All
callbacks finish synchronously before the transfer ends. A checked
[retained row-backed placement](v3-paged-consolidation.md#retained-row-backed-placement)
lends its exact registered predecessor witness and live count without
row or key callbacks.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Current owner and ordered change set | Check the registered latest root, table names, layout, schema, live and consolidated counts, absolute RowId high water and minimum frame geometry. Allocate TableIds for new names in encounter order. | One private sequence of checked table bindings, or definite rejection. |
| Exactly one existing table with a checked point change | Bind the key through the predecessor index and confirm its checked RowId and descriptor. A right-edge append also copies the preceding row witness from the immutable input. For an update of a native column row retain its segment witness. An unchanged operation retains all previous data roots. | The ordinary checked sparse row, index and name paths stage the same successor. Out-of-shape points use general replacement. |
| Existing table with an admitted retained row placement | Verify its exact predecessor, owner, schema, live count, RowId bound and row-backed placement decision. | Encode one successor descriptor with advanced revision and consolidated count while preserving its prior data roots. No row or key callbacks are reached. |
| Read a replacement | Resolve typed rows in increasing RowId order and encode the existing record roles. Keep the requested logical placement prefix, including a physically row-backed prefix for data outside the BIGINT segment shape. For eligible prefixes encode one bounded column group at a time through the ordinary column role. | A checked row directory and optional segment root with the exact successor RowId association. |
| Build a unary index | Resolve one checked key ordinal at a time. Require in-range ordinals and strict canonical key increase. Bind a large TEXT key to its exact newly encoded row overflow. Emit bounded groups into leaves, then read checked private fence streams for branch levels. | A unary index transports each physical key and matching RowId exactly once. Optional compound keys keep their schema authority. |
| Complete replacement set | Encode fresh descriptors only for changed tables. Retain the checked references of every other descriptor. Advance the catalog, identity and root through the existing allocation profile. | A complete private after-image sequence for one WAL or a definite failure that leaves the base untouched. |
| Current root still owned when publishing | Apply the single checked WAL using the mode-specific anchor installation and retirement sequence. | The admitted durable anchor pair selects the exact target, or the I/O result is indeterminate and follows ordinary recovery. Older retained roots continue to resolve their original contents. |

Empty successors retain their schema, storage and absolute RowId high
water. Returned rows preserve gaps and encounter order. An existing name
keeps its TableId and schema version and reference. A new name records
one fresh schema version. Local schema, value and index bounds are
checked before deriving addresses or borrowing lane spans. The checked
input must remain unchanged across the additional indexed and column
passes.

For a dense, non-nullable BIGINT schema within the inline record bound,
the planner borrows the private table buffer as the sole row authority
instead of receiving an arbitrary row callback. Bind its exact owner,
width and admitted row extent at preparation.
Each ordinal request still admits the spool frame and validates every tag,
including when building only the unary primary key. The
[checked stream borrow](v3-private-sql-rows.md#checked-bigint-row-borrow)
supplies canonical cells for inline row packing and direct key decoding.
Copy the row into bounded record scratch before requesting another row
from this owner. An ordinary row returned by the same decoder follows
the existing geometry, type and index checks in the same order.

A consolidated group may reuse the same checked private stream for its
second pass. Only the complete nonnullable inline BIGINT shape and the
exact private table owner admit this transfer. After checking the frame,
all tags and the original row identity and width, decode its cells into
the bounded column-major group. Before writing any lane, admit the exact
output extent `(C-1)*stride+1` using checked division and remainder. The
stride is the group's active row count, including a short final group.
Each checked tag has a canonical signed 64-bit payload, so all lanes can
be decoded in source column order without a tagged row allocation. No
validity bitmap is demanded for the admitted nonnullable columns. An
ordinary row returned on specialization decline follows the existing
per-column type and nullability checks. No borrow survives the next row
request. Publish the group coordinate only after every row succeeds.
A failure discards preparation and retains the original diagnostic.
Nullable, wider and arbitrary callback sources retain their ordinary
transposition. Sparse replacement retains the ordinary callback.

For `G` active group rows and `C` columns this transfer checks `O(GC)`
encoded cells and decodes `O(GC)` signed values, using the existing
`O(GC)` private column-major scratch and at most one borrowed row.
The checked stride and bounded group geometry make the strided writes
disjoint for distinct row ordinals; no destination cell is used prior
to successful group admission. The specialized path removes boxed row
allocation and repeated validity updates for nonnullable data. It
issues the same ordinal reads in the same order and the same sequence
of segment and directory images, including on short groups and fallback.

For `N` reached rows, `C` columns, `V` typed bytes and `I` index pages,
row writing uses `O(NC + V)` encoding work plus the existing catalog
and directory construction. An eligible segment reads its prefix once
more to transpose bounded groups. Unary traversal adds the caller's
sort and ordinal-read work, one key pass and one checked transfer per
promoted fence. Under the existing node occupancy and maximum height,
the number of promoted fences is `O(I)`. TEXT comparisons account for
the compared bytes. Resident payload is limited to the largest
admitted row or one column group and bounded index packing buffers.
Directory fences, staged images, metadata and private scratch remain
within their finite existing or derived limits. A sparse ordinal
scratch record retains only overflow witnesses required by large keys.
Every failure before WAL arm discards the private file owners.

For an admitted point, the caller proves that the successor differs
only by the supplied operation and binds it to the observed table
revision. Point publication reads and copies the already bounded physical
tree paths. An inline row point UPDATE with an unchanged BIGINT or TEXT
primary key retains the original index. An inline TEXT key needs no
index overflow witness in this format. A column point update leaves the
original manifest and index root visible in the successor and writes
one row overlay. A no-op keeps all data roots while advancing its
descriptor revision. The source checks still visit the full logical
mutation input. This optimization limits after-images and physical
publication I/O to the copied ancestor paths.

Verify stable and exhausted RowIds, mixed typed rows, empty and
consolidated successors, compound schema, ascending and descending
source keys, oversized TEXT with its row overflow owner, malformed
ordinal streams, multiple tables in one WAL, unchanged descriptor
references, pinned readers and full redo after installation failure.
