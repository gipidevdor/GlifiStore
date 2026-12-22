# V3 durable BIGINT column segments

- Status [I] implemented and locally verified for admitted BIGINT SQL layouts.
- Evidence [native durable paging](../../../engineering/evidence/native-v3-durable-page-execution-local-2026-12-12/README.md).
- Requirements GFS-FINAL-PAGED-HTAP-001 and GFS-STORAGE-001.
- Decisions [ADR 0054](../../adr/0054-v3-durable-bigint-segments.md) and
  [ADR 0068](../../adr/0068-v3-packed-column-witnesses.md).
- Composition [V3 wire](../storage-v3.md), [BIGINT block](bigint-column-block.md),
  [row directory](v3-row-cursor.md) and [root epochs](v3-root-epochs.md).

One manifest binds a table and schema version to one immutable segment.
The row directory remains the visibility authority. A segment locator binds a
zero-based ordinal to the exact RowId and row version stored in the segment's
witness. A replacement publishes a new descriptor, directory and manifest
under one V3 target. An older reader retains its own descriptor and root.

The opt-in [incremental dirty-group refinement](v3-incremental-column-groups.md)
can retain the predecessor's segment identity and untouched qualified group
refs with a new manifest and path-copied directories. Its dense nonnullable
BIGINT scope and original witness versions preserve the existing locator and
snapshot contracts. Ineligible geometry delegates to ordinary placement.

The admitted schema consists entirely of nullable or nonnullable BIGINT
columns. Each logical 256-row tile has a RowId/version witness and one
canonical BIGINT block for each column. A physical column block page packs
up to seven consecutive logical blocks of one column. The final group
records its exact active length. Blocks retain the signed values and NULL
semantics of the existing BIGINT codec. The caller selects the ordinary row
placement for other schemas.

| State and guard | Action | Result |
| --- | --- | --- |
| Private, nonempty extent and valid schema | Admit checked page count and exact callback ownership. Visit identity tiles and column blocks in directory slot order. | Ordered private pages or the first selected failure. |
| Preparing, each dense subtree's children are complete | Encode its checked directory after its children. Encode the manifest once its entire directory exists. | A qualified reference for the composing V3 commit, whose private plan owns every image. |
| Unchecked, retained root admits the manifest | Read its exact frame and validate its owner, schema width, exact descriptor prefix extent and qualified root reference. | A segment cursor bound to this manifest without reading a column or witness yet. |
| Bound, reached locator | Check segment identity and ordinal. Walk the bounded directory to the appropriate witness tile. Confirm RowId and version before retrieving requested columns. | A checked SQL NULL or BIGINT, an owning complete row, or the first reached failure. |
| Dense copy, reached locator in a tile without a complete nonnullable witness | Check the row witness, then resolve all columns in schema order. A successful dense copy can retain the tile coordinate only when the schema excludes NULL in every column. | Original column checks and first error. Optional range selection uses the fully checked key and only exposes values on a hit. |
| Dense copy, reached locator in a tile retained by this reader | Check the RowId and version as usual. The tile coordinate proves that each column frame holds the same checked, nonnullable tile. Evaluate an admitted inclusive signed range from its one key lane before copying the row. | A miss needs no other lane copies. A hit copies checked cells in schema order. Both settle the ordinary catalog and SQL charges at the caller. |
| Dense selective range, all columns nonnullable and width fits the raw group cache | Check the exact row witness. On a new tile, load and validate every block in schema order using the ordinary block geometry, canonical delta, overflow, NULL and extent rules. Borrow each checked block from its own immutable raw group frame. Install the complete tile coordinate only after all blocks succeed. | A complete ordered collection of checked views without decoding unselected values. |
| Dense selective range, complete checked views retained for the tile | Check the exact locator, decode the checked key from its retained block and evaluate the inclusive range. Decode the remaining schema lanes only on a hit. | The same full-row result or checked exclusion key. The skipped payload words were already checked for every possible decoding failure by block admission. |
| Load another column tile | Invalidate the dense retained coordinate before replacing any column frame. A failed dense copy cannot publish the new coordinate. | Returning to a previous tile requires the original checked path. |
| Preparation or read failure | Abandon the private write plan or return the read failure while retaining checkpoint authority. | The storage component publishes neither a partial value nor a root. |

Directories use dense radix coordinates. Each group contributes its active
witness slots followed by one logical column slot in schema order. Each
slot contains a qualified physical page reference. Every directory node has the expected level, aligned first
slot and exact child count derived from the manifest extent. Its fixed slots
contain references with nonzero birth, addresses distinct from their parent's
and births at most the parent's. The snapshot bounds every supplied child reference.
Child nodes and terminal pages verify their own precise owner and ordinal
coordinates. A shared physical address used for inconsistent roles or
coordinates rejects when the conflicting reference is reached.

The manifest uses a fixed body with the `GCM3` tag, witness geometry mode,
canonical zero padding, 64-bit table, schema, segment and row count, 32-bit schema width and one
qualified directory reference. A `GCD3` directory stores its level, child
count, owner triple, first slot and a dense array of qualified references.
A `GCW3` witness page stores its exact row count, owner triple, first ordinal
and increasing RowId/version tuples. A `GCP3` column block page stores its
owner triple, first group ordinal, exact active rows and column ordinal.
The suffix gives the exact lengths and bytes of the admitted logical
blocks. All integer fields and references use little-endian wire codecs.

Let `R` be rows, `C` columns, `T = ceil(R / 256)` and
`G = ceil(T / 7)`. Terminal slot count is the mode's exact witness page
count plus `G * C`. The physical terminal count equals that bound in
modes zero and one and can be smaller in mode two. The directory uses
the sum of successive rounded radix quotients until the root. Reject
an overflow or a count beyond the V3 address space before traversal or
allocation. Build needs one radix child array per occupied level and one
logical tile with its bitmap and encoded group scratch. The private page
sink retains the admitted plan. Build time is linear in `R*C` and emitted
page bytes.
A read requires at most one directory path, one witness and one column
block per uncached column for its requested slot. Cached directory frames
retain only one path. Column cache entries bind the immutable reached group
or tile before exposing a lane. Resident scratch is bounded by the schema
width times one native tile and by a 4 MiB allowance for raw group
frames on schemas up to 256 columns. Wider schemas admit all the same
columns and cache the decoded tiles instead of retaining raw group
frames. Each reader maintains its own scratch and borrows an externally
serialized page source. Releasing it drops all those borrows. No synchronous
read is cancelled from another thread.

On a checked tile with no NULL lanes, reconstruct its native scratch
through the [nonnullable block decoder](bigint-column-block.md#nonnullable-tile-reconstruction)
and the exact full-range validity mask. Mark the tile complete only
after the checked reconstruction succeeds. A tile with any NULL lane
uses the original per-cell decoder. This changes neither the witness
and page request sequence nor tile admission. A unary projected reader
uses the same checked witness, column coordinate and tile frame, and
returns the one nonnullable native lane instead of constructing a Value.
Frame replacement, NULL checks, logical row order and failed block
diagnostics stay under the existing owner and guards.

The dense coordinate is valid only inside one reader with the original
immutable segment owner and checked tile frames. A row override stays on
the ordinary checked record path. The first dense probe at each tile
preserves the full ordered page reads even when its key is outside the
requested range. A later checked locator in the same tile can skip copying
excluded cells because the ordinary reader would only borrow those already
validated nonnullable lanes. Nullable schemas and tile misses retain the
complete read. The page request count, row order and failed witness or
column diagnostics remain the same for the full dense read.

The selective range variant uses checked block views only while the width
fits the existing bounded raw group cache. A block's checked open has
already verified every delta, including signed-rank headroom, canonical
range, validity bits and padding. Nonnullable admission forbids NULL.
The exact witness and tile geometry bound every lane coordinate, so later
value access cannot introduce a data-dependent failure. This permits
skipping reconstruction of nonselected values after checking their block.
The view borrows its original column frame's raw bytes. Any ordinary
frame replacement retires the complete view coordinate before touching
those bytes. New range preparation clears the previous coordinate and
invalidates decoded tile coordinates before reusing the frames. A partial
block failure exposes no new complete-view witness. A nullable or wider
source retains the original dense copy strategy and its diagnostics.

For `N` reached rows, `C` columns, `T` tile transitions and `M`
selected rows, the complete raw block checks and page requests remain
identical in a selective traversal. Reconstruction requires at most
`N + M(C-1)` value reads plus up to one repeated key per selected row if
the owning transfer decodes all columns. The ordinary route reconstructs
`O(NC)` values across the admitted tiles. Auxiliaries add one checked view
per existing raw frame and a tile coordinate, bounded by the same
256-column and raw group memory limits. The scalar statement still
settles its row, cell, byte, predicate and projection work in encounter
order. Callback readers can fail at the original reached block, before
any later locator. A changed range key may use any admitted view in the
same tile without introducing a different page order.

For `R` reached rows, `C` columns, `T` admitted tile transitions and
`M` matching rows, the retained range path uses `O(R + (T + M)C)` work
for selecting and copying decoded lanes after the ordinary block checks.
With a fragmented layout `T` can equal `R`, so worst-case work stays
`O(RC)`. The ordinary per-tile decoding and page I/O remain part of the
cost. The retained coordinate adds constant state and no extra I/O.

An indexed owning point read uses a fresh segment reader. After binding the
manifest and validating the exact locator, it can reuse one page image for
the column groups instead of allocating separate decoded frames. It requests
the same directory and group pages in schema order as a fresh ordinary row
read, verifies the complete reached block (including the nonrequested lanes),
and checks its active extent and declared nullability before copying the one
requested value. Checked block admission bounds the lane and rank addition,
so reconstructing the other values cannot affect the first data diagnostic.
Each block view expires before the page image is overwritten. No column
cache, view or partial row escapes the single point read. A callback failure
returns at its original page, and row budget, expected-record and typed-key
checks remain at their original caller boundaries. The admitted reader still
uses the original retained frames for repeated and projected access.

For `C` columns and `T` active lanes in the point's tile, both routes check
`O(CT)` encoded lanes in the worst case and issue identical bounded page
requests. The single-row route reconstructs `C` values rather than `CT` and
uses one raw page of scratch in addition to the directory path, witness,
schema-width frame references and owning SQL row. The original route retains
decoded arrays for each reached column. Empty, invalid and stale locators
fail before group access, short and nullable tiles use the identical checked
block, and no new generation, index authority or storage format is introduced.

The SQL placement planner charges the segment page upper bound before
traversing source values. It admits the column route within 32 fixed
frames plus four times the page count of the fixed-width tagged row
payload. The fixed allowance admits small tables with useful column
blocks. The ratio bounds underfilled pages for very wide or sparse
tables. Other shapes retain checked row locations within the same SQL
layout. When a new decision moves away from an existing segment, the
writer prepares the complete replacement row directory and descriptor.

An exact non-key point update can replace a prefix row through a row
record in the same directory position. The SQL planner verifies every
old cell against the checked segment position and accumulates the same
canonical inline witness used by the row planner. It carries the exact
segment, ordinal and version into the directory edit. The successor
overlay is newer than the retained manifest. Other prefix positions
resolve through the immutable segment. Later scans admit an overlay only
when its directory version is newer than the segment's page generation.
Repositioning or deleting a prefix row takes the ordinary publication
route with a new checked layout.

Verify canonical extent and NULL handling, full and short groups, sparse
RowIds and exact versions, cross-directory navigation, binding precedence,
reached corrupt pages, and a projected scalar that reads no other columns.
SQL write preparation, dependency revalidation, snapshot publication and
resident transitions retain their own acceptance obligations.

## Packed witness geometry

[ADR 0068](../../adr/0068-v3-packed-column-witnesses.md) extends the
checked manifest's reserved little-endian 32-bit field at byte offset
four. A value of zero retains one witness page per 256-row value tile.
A value of one admits up to three consecutive value tiles per witness
page, within the existing seven-tile column group. Mode two, described
below, uses the same witness geometry. Other values reject at manifest
admission. New segments with more than 256 rows use mode one or two,
and shorter segments retain mode zero. Mode one with at most 256 rows
is noncanonical. Previously stored mode-zero segments retain their
original interpretation and physical extent.

| State and guard | Action | Result |
| --- | --- | --- |
| Plan known nonempty segment dimensions | Select the canonical witness mode. For `T = ceil(R/256)` value tiles and `G = ceil(T/7)` groups, establish the exact witness count `(G-1) × ceil(7/W) + ceil(((T-1) mod 7 + 1)/W)`, where `W` is one or three. Bound this count and `G × C` before computing directory slots. | Exact manifest, directory and terminal slot count before source access. |
| Write a group | Emit its witness pages in increasing ordinal order, each covering up to `256 × W` rows, followed by its unchanged column pages. Every witness entry preserves the original exact nonzero RowId, version, owner, ascending sequence and first ordinal. | One canonical manifest-selected geometry. A rejected encoder leaves its private plan unacknowledged. |
| Bind an admitted manifest | Validate its envelope, exact size, mode, owner tuple, table prefix and column count. Compute the matching geometry with the same checked bounds. | A reader for the exact old or packed directory. |
| Reached locator in a different witness page | Locate the group, witness slot and first ordinal from the manifest geometry. Check the actual reached page, owner, first ordinal, exact active row count, full ascending RowId and version sequence before retaining any initialized lane. | A complete checked witness page, or the first reached error for this page. |
| Reached locator in the retained witness page | Check its exact segment, ordinal, RowId and version before any column block read. | The ordinary checked requested value or row. No coordinate from another page/owner can be reused. |
| Verify storage or graph reachability | Visit each physical witness page once in group order, then its column pages and their original tile checks. | Every manifest-admitted terminal slot and directory path is reached by the existing verifier. |

The witness page's payload format is unchanged: at most 768 rows,
each 16 bytes, plus a 40-byte prefix, fits the 16 KiB envelope.
The short final witness page never crosses a column group boundary.
All logical values, RowId assignments, versions, column tile
coordinates and reader output order remain unchanged. An old mode-zero
page preserves its original validation boundary. In modes one and two a reached
physical page validates all its witness entries before exposing a lane,
including an invalid later entry in the same page. This is the new
checked-page granularity; no unchecked witness is inferred from a
valid requested lane. Column-group validation and exact stored values
remain independent.

The writer and reader retain at most 768 row witnesses (12 KiB).
Directory traversal remains logarithmic in the admitted terminal count.
One locator requests at most one witness page; increasing traversal of
the whole segment reaches fewer witness pages in modes one and two. The existing
conservative per-value-tile unary replay bound remains valid. Encoding
and validation still cost linear work in the witness entries and
physical page bytes. The exact owner and slot geometry are checked
before subtraction, division, allocation or I/O. Verify old and new
manifest modes, full/short packed pages, group and radix cuts, exact
locator versions, malformed reached witness entries, first transfer
failure and both storage verification interfaces.

## Physical extent and open refinements

### Packed column group pages

[ADR 0069](../../adr/0069-v3-packed-column-group-pages.md) admits
manifest mode two for a nonnullable BIGINT group shape of at least
four 1,792-row groups and eight through 32 columns. Admission is
independent of worker availability. The
manifest retains mode one's exact witness and logical directory
geometry. No source value is needed to admit the previous complete
mode-one physical frame count as an upper bound. Mode two can use
ordinary single-group pages. A declined batch or short group retains
the ordinary checked scalar source and uses the same packing rule.

The carrier body starts with `GCS3`, a positive column count (2 through
32, u16), active row count (u16), the exact owner triple, first group
ordinal (u64), first column ordinal (u32), and zero u32. This 48-byte
prefix is followed by one little-endian u16 length per group and their
unchanged canonical `GCP3` payloads in adjacent schema order. The exact
body length, column span and all subextents are checked before any
payload is borrowed. The column span is confined to the same group and
logical radix leaf. Each logical slot inside that span must carry the
same exact qualified carrier reference. The reached inner group still
checks its own owner, ordinal, row count, column and tile geometry.
Its blocks retain their original canonical checks. A standalone
`GCP3` page retains its original checks in mode two as well.

| State and guard | Action | Result |
| --- | --- | --- |
| Admitted private group | Starting at the next logical column, inspect completed encoder results or invoke the ordinary scalar encoder in schema order. Admit the maximal successful adjacent prefix fitting the carrier bound and the current radix leaf. Retain at most one scalar encoded lookahead or its error until its own coordinate is reached. | One standalone image for a single column or one packed image for the successful multi-column prefix. |
| Successful private append | Retain only the exact returned qualified reference and logical prefix end. Each subsequent slot in that prefix emits the same reference without an additional page append. | The original logical slot count and radix order, with fewer physical frames. |
| Next column without a prepared result | Execute the existing scalar preparation unless its exact slot already owns a pending lookahead. | One immutable canonical group payload or its original failure. |
| Reached logical slot in mode two | Walk the ordinary directory path. Read and check the exact referenced physical envelope unless a retained immutable owner has already admitted it. Validate the carrier geometry and the complete declared reference span in the reached radix leaf. | Checked physical owner and bounded group payload spans. |
| Reached requested group | Validate its exact inner group at the requested schema coordinate, then validate the requested tile with the existing checked BIGINT block decoder. | Only checked lanes or the original logical group/block failure. A later inner block is not decoded speculatively. |
| New carrier or failed group | Retire the affected borrowed tile views before changing their owner. Publish a new raw group coordinate only after its successful group admission. | Independent retained views keep their own immutable page owner. |
| Verify storage or graph reachability | Visit every logical slot in encounter order and validate all inner blocks. Retain one admitted immutable carrier while its following slots name the exact same reference. | Every physical carrier and every logical group is checked, including storage hidden by row overrides. |

Worker group loads and parallel encoding retain their existing logical
source order and deferred per-column encoder outcomes. Packing uses
those already completed results. The scalar encoder invokes the
same column and tile callbacks once in their original order. It may
prepare one column beyond the fitting prefix, retaining that exact
payload for the next physical frame. No later scalar callback occurs
after a failed column. On failure of a later encoder, the successful
prefix is appended before that failure is returned at the later slot.
An earlier physical append failure takes precedence over a pending
lookahead error. The physical appender failure order follows the actual
admitted frame sequence, and the scalar source may have visited the
bounded private prefix before that transfer. A failed append or
encoding leaves all images private. Equivalent successful scalar and
worker inputs produce identical carrier and directory bytes. The
old modes retain their original physical order. A reached mode-two
carrier validates its whole envelope and mapping before its first
logical group, so corrupt shared physical metadata can reject an
earlier request within that carrier. A malformed later inner group
or tile remains a later logical failure. SQL row, cell and comparison
charges stay at their existing encounter coordinates.

Each maximal group payload, even with full 64-bit nullable blocks, plus
the carrier prefix and one length fits the physical page. Thus packing
emits at most the original one page per logical column. Directory,
witness and manifest counts are unchanged. Frame admission remains
the original checked upper bound, so a shape rejected by that bound
still rejects before source traversal. The actual private append
count determines the published extent. The writer inspects each
encoded column at most twice (once at an overflow cut and once
as the start of the next carrier), copies its body into the carrier,
and retains only the existing bounded worker group scratch or one
scalar lookahead body plus one physical carrier body buffer. A bounded
in-place shift makes space for the actual length table before sealing.
Next-fit adjacent packing is linear in encoded bytes, with no global
bin search or work depending on the total segment residency.

A retained mode-two raw frame holds an immutable shared carrier
owner. Each reached column establishes its own checked group view.
A weak reference to the last carrier permits adjacent schema columns
to share bytes after following their own logical directory edge.
The number of retained carrier owners is at most the number of
reached column frames, each at most 16 KiB, within the existing raw
frame allowance. Point and verification traversals instead retain
one raw image and its checked carrier coordinate. A fresh request
never uses a view from another segment or incarnation. Single-column
projection retains at most one carrier and a directory path; a
full-row visit can amortize the physical request over its packed
columns. Physical page budget charging occurs on actual reached
images. The existing per-logical-slot upper bound stays valid.

For the scale fixture with one million rows and 30 columns, the
256-row tile bit widths are bounded by 8, 10, 3 and 13 for the
remaining 27 columns. These imply a full group fits in at most six
carrier pages before radix cuts, versus 30 ordinary pages. At 559
groups, the column extent could fall from 262 MiB to about 53 MiB.
This is a geometry estimate, not a measured native result. Wide
values can still consume one physical page per column. Verify old
and new modes, short and full groups, radix cuts, exact old/new
results and callbacks, malformed shared mapping, corrupt later
inner blocks, mixed standalone/packed pages, worker refusal and
private append faults.

The segment has fixed logical column geometry. For `R` rows, it
admits `T = ceil(R / 256)` value tiles and
`G = ceil(T / 7)` groups, each with a logical slot per column. Mode zero
owns `T` witness pages. Modes one and two pack them within each group.
There are also the manifest and bounded directory levels. In modes zero
and one, each column slot owns one 16 KiB physical page even when its
encoded payload occupies only a fraction of that extent. Mode two
can share that page within the checked adjacent slot range. A witness
page stores 16 bytes per reached lane and a fixed header.

For one million rows and 30 columns, the original one-tile geometry
allocates 3,907 witness pages (61.05 MiB). The packed mode allocates
1,675 witness pages (26.17 MiB). Modes zero and one allocate 16,770
group pages (262.03 MiB), which is the mode-two upper bound. For
comparison, the tagged row representation fits 54 such records per page,
with 18,519 record pages (289.36 MiB). The full row directory adds 2,956
pages (46.19 MiB), and a rebuilt unary BIGINT primary index adds 1,233
pages (19.27 MiB). Retaining an already admitted index avoids the latter
rebuild where the selected publication strategy permits it. The fixed
group extent and per-row witnesses explain why a smaller bit-packed
payload need not reduce the allocated file. Each new complete page adds
its corresponding WAL and main-file transfer.

An open design alternative encodes a dense increasing RowId sequence
and uniform versions as checked runs,
retaining explicit witnesses for fragmented and mixed-version inputs.
This design needs an ADR and a reviewed operational refinement before
implementation. The reader must validate the exact typed owner, slot
geometry, lane identity, all reached bytes and first failure order, retain
bounded random access and handle existing V3 pages. The writer must bound
packing and ownership by actual compressed bytes and a checked worst-case
extent for full-width or adversarial values, with an ordinary fallback
when the compact representation provides no benefit. The tagged row
codec and per-row directory remain separate extent limits for unconsolidated
table storage.

Current consolidation preserves earlier immutable page addresses. General
page reclamation is an explicit checked graph traversal, admits at most
256 Reserve credits and remains blocked by retained older participants.
Reusing credits avoids future extent growth but does not reduce the
committed high water. Repeating a full graph traversal at every small
commit would add work proportional to the retained database. Scalable
retirement, free-page ownership and physical compaction require separate
bounded models and durable transitions that preserve registered snapshots,
recovery and exact incarnation checks. They remain open.
