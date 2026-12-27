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
Each physical row request still admits the spool frame and validates every tag.
The [dense unary leaf refinement](#checked-dense-unary-leaf-transfer)
may discharge a second payload request using the complete checked sequence. The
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

## Checked dense unary leaf transfer

Refinement of [ADR 0107](../../adr/0107-v3-checked-dense-index-leaves.md)
for GFS-V3-PRIVATE-SQL-001 and GFS-OPT-001.
The operator maps each admitted sorted ordinal to its exact signed BIGINT
and RowId. Its identity is the empty mapping. Concatenation is ordered and
strict at every adjacent boundary. NULL keys cannot enter this domain.
The source is one immutable private buffer, borrowed synchronously for the
whole preparation under the existing writer. A scratch read checks its actual
bytes. A completed record pass retains only numbers, never borrowed cells.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Ordinary replacement with the exact admitted dense unary owner | Check every row in encounter order and stage its content. Require positive bounded consecutive RowIds, complete nonnullable BIGINT cells, and signed keys increasing by exactly one without wrap. | The existing complete construction proof or irreversible decline to ordinary index construction. |
| Row directory settled, required segment settled, complete proof for the same source, width, count and primary column | Resolve every supplied sorted ordinal in order, even when the sequence appears to be the identity. Check the original ordinal bound, then strict increase against the preceding admitted ordinal. | The callback error, out-of-range ordinal or first duplicate/inversion retains the ordinary diagnostic. |
| Admitted ordinal i | Derive the exact checked pair (first key + i, first RowId + i). Fill one bounded typed leaf. Validate the first item of a following group before emitting a full preceding leaf, as in ordinary packing. | The existing canonical leaf encoder emits the same keys, payload and page order. |
| Completed leaf | Retain only its ordinary minimum fence in the existing bounded fence owner. Feed all higher levels through the shared branch packer. | The ordinary checked root or the first planning failure. Only acknowledged publication lends the construction to readers. |

For a complete checked sequence the first coordinates plus every in-range
ordinal lie between the actually observed endpoints. Its positive step and
the row cap prove that the signed addition and unsigned RowId addition fit.
Comparing ordinals is therefore equivalent to comparing corresponding signed
keys, including a key interval crossing zero. Strict increase for N in-range
ordinals proves a permutation of all N rows. The caller cannot invalidate the
already checked relation by providing an out-of-order key callback. No new
physical payload read is required after the row and optional segment passes.
Ordinary sources, gaps, non-unary shapes and missing proof capacity retain
the original checked payload read and overflow handling. A string callback,
a prior generation and a reopen supply no construction authority.

The ordinary leaf slot plus eight canonical key bytes fixes the capacity L.
The ordinary memory budget admits L fixed entries; only wire space binds.
Leaf work takes O(N) callbacks and O(N) typed encoding, O(L) temporary entries
and the existing bounded fence staging. The output requires Ω(N) entries.
This removes a complete O(NC) checked payload traversal and associated
scratch I/O for C columns. Decline adds O(1) work beyond the already required
row witness and ordinary route. There is no new file, format, sync, epoch,
worker or recovery state. A failed private plan leaves the base root unchanged.

Verify exact image equality against the ordinary callback source, leaf edges,
signed extrema, both layouts, a failed callback at the lookahead, a repeated
ordinal, out-of-range ordinals, reopen and fallback after a gap. Qualify load,
commit including final checkpoint, process peak RSS and reopen separately.
