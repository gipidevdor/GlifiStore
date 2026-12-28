# Chapter 4. Durable storage, transactions and recovery {#book_storage}

@ref book_sql "← Chapter 3" · @ref book_contents "Book contents" · @ref book_verification "Chapter 5 →"

@tableofcontents

Durable storage connects the logical identities of SQL tables and rows to
their physical representation, while transaction publication establishes when
a prepared change becomes visible. In the V3 format, the main file and its
write-ahead log (WAL) jointly constitute the durable database. In-memory
databases share the SQL semantics and transaction dependency rules and
publish their generations directly in memory.

The byte counts in this chapter describe the V3 format. One KiB equals
1,024 bytes and one MiB equals 1,048,576 bytes. The mathematical arguments
establish representation and transition invariants under stated premises.
Native tests exercise particular implementations and transitions.
Persistence across physical device power loss, general transaction
serializability and complete SQL conformance require separate qualification.

## 4.1 File coordinates and checked bytes {#book_storage_coordinates}

The file begins with two 16 KiB anchors at byte offsets 0 and 16,384.
The mirrored protocol stores the same committed generation in both slots
at a clean checkpoint. Production alternating publication retains the
exact preceding anchor in the other slot, as described in the recovery
section.
A generation-zero database contains these two anchors and no data pages.
Subsequent allocation uses positive, one-based page IDs.

Let B = 16,384 be the full page size, A = 2B the data start and H the
inclusive high-water page ID. The last byte of page i is at
A + iB − 1. Therefore the following equations describe all stable
main-file addresses.

| Quantity | Equation |
| --- | --- |
| First byte of page i | `offset(i) = A + (i − 1) × B` |
| End of the current extent (exclusive) | `end(H) = A + H × B` |
| Maximum representable page ID | `floor((INT64_MAX − A) / B) = 562,949,953,421,309` |
| Available role payload | `P = B − 64 = 16,320` bytes |

For example, page 6 occupies the half-open interval [114,688, 131,072).
For distinct admitted page IDs i and j, the corresponding page intervals
are disjoint. Every positive ID at most H denotes an interval within the
main extent. The implementation verifies the signed-offset, platform and
configured quota bounds before calculating the product, ensuring that the
integer arithmetic is free of overflow. Addressability and available disk
capacity are independent quantities.

A physical reference is `PageRef{id, birth}`. Both coordinates must be
positive for a nonnull reference. Only (0, 0) encodes null.
The root epoch determines the admissible maximum ID and birth.
A reused physical address obtains a new birth, so a stale reference cannot
successfully interpret the new page. This distinction between address and
incarnation prevents a common storage error in which an old pointer silently
acquires a different logical object.

The page envelope establishes physical identity and integrity over the
complete image, including padding. Role-specific validation subsequently
interprets the payload. The layout below identifies the fields common to
all pages. The wire specification defines the format identifier, version
and specialized payload formats.

| Page field | Offset | Size |
| --- | ---: | ---: |
| Magic, kind and flags | 0 | 8 |
| Physical page ID and birth | 8 | 16 |
| Database identity | 24 | 16 |
| Payload extent | 40 | 4 |
| CRC32C | 44 | 4 |
| Reserved zero bytes | 48 | 16 |
| Role payload and zero tail | 64 | 16,320 |

The little-endian wire codec gives each field a fixed representation.
The Castagnoli CRC32C covers the complete page with its own checksum field
zeroed. A file identity binds the main file, WAL and pages. Identity comparisons
detect foreign pages, while the checksum detects accidental corruption.
Because an adversary can create arbitrary bytes with corresponding
checksums, admission also requires valid types, ownership, bounds,
ordering and resource limits.

When following a page reference, the reader first establishes the actual
file and registered epoch, then verifies the position, role, incarnation,
extent and checksum before interpreting payload fields. A decoder borrows
immutable bytes through that validated owner. Native typed page faults
invoke the shared payload validator after the file owner has verified the
same page image, eliminating a duplicate envelope validation. Generic
callback readers perform the full envelope and payload validation
themselves.

See @ref storage_format, the
[wire specification](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/storage-v3.md),
and the implementation in
[wire.hpp](https://github.com/gipidevdor/GlifiStore/blob/main/src/storage/paged/wire.hpp) and
[wire.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/src/storage/paged/wire.cpp).

## 4.2 Catalog, descriptors and logical identity {#book_storage_catalog}

@image html book-storage-graph.svg "Figure 4.1. Typed page graph of one durable RootSet."

[Open Figure 4.1 at full size](book-storage-graph.svg)

The anchor binds a RootSet to a file identity, generation and extent.
The RootSet contains the current catalog reference and allocator authority.
A catalog tree maps canonical SQL names to stable table identities and
checked descriptors. Its leaves compare names lexicographically as unsigned bytes. The parser
canonicalizes identifiers before the tree comparison. Long names may
reference their complete bytes in the validated schema stream. The
fixed-width prefix suffices whenever it determines the comparison.

A table descriptor stores the stable TableId, schema version, physical
table revision, requested storage mode, RowId high water and typed roots.
Its role body is 104 bytes, 112 bytes when it stores a positive consolidated
prefix, or 120 bytes when pure placement retains a distinct older logical
revision. It binds the immutable schema and the
optional row-directory, unary physical index and segment roots.
The schema is recovered from a separately validated stream. The descriptor
defines the identity and extent of the table's storage placement.

The directory is an ordered map from RowId to row version and location.
A positive RowId survives relocation, UPDATE and consolidation. DELETE
retires the row while preserving monotone identity issuance. An append of
n rows after the previous high-water mark q requests the interval
[q + 1, q + n]. Admission requires `n ≤ UINT64_MAX − q` before assigning
the interval. Rejection preserves q. Successful publication includes both
the new high-water mark and the accepted rows.

For a table with live RowIds (1, 2, 4), the encounter ordinal of RowId 4
is 2 (zero based). Deleting RowId 2 and inserting one row yields live
identities (1, 4, 5). RowId issuance is independent of SQL key reuse
and physical relocation. A dense-identity witness permits direct ordinal
calculation only when it establishes the complete live sequence of the
specific generation. Resident paths with fragmented identities use a
validated run mapping between ordinals and RowIds.

A checked counted directory can additionally establish the live encounter
rank of a fragmented RowId. Its coordinate is the number of live identities
strictly below that RowId in the exact retained generation. Tombstones
contribute zero and neither their version nor the high-water mark by itself
establishes a live ordinal.

### A checked directory entry

Directory leaves use ascending positive RowIds. Branch lower fences direct
the reader to the last minimum at or below the lookup key. During descent, the reader verifies the actual child minimum,
the inherited exclusive upper fence and the successive decrease in
tree height. Each validated leaf entry specifies exactly one of three
location variants.

| Location | Coordinates and interpretation |
| --- | --- |
| Record | Qualified row-page reference and positive, one-based local slot |
| Segment | Positive segment identity and zero-based ordinal |
| Tombstone | Zero location fields, with the directory's version retained |

For a record locator, the row-page decoder verifies the table identity,
schema, complete slot geometry, RowId and version. For a segment locator,
the segment witness must identify the corresponding RowId and version
before value access. Both paths resolve the same logical row. A witness
mismatch yields a corruption error at the accessed location.

### Why the compact leaf preserves identity

The original directory entry occupies 48 bytes. Its compact representation
occupies 33 bytes. The compact record variant stores RowId and version
as full 64-bit values, a one-byte tag, and two full 64-bit location fields.
One location field is `x = (page_id << 10) | slot` and the other is the
original birth. The existing maximum row-slot count is 776. An admitted page ID fits
in 54 bits and a slot fits in 10 bits. Their packed fields therefore
occupy disjoint bit intervals.

The inverse is `slot = x & 1023` and `page_id = x >> 10`.
Applying the inverse to any admitted pair recovers both original
coordinates. Hence equality of packed coordinates entails equality of
the original pair. Segment and tombstone variants preserve their own
full coordinate domains. The page validator verifies the mode, exact extent and every entry before
exposing the leaf through a borrowed view.

For a payload capacity P = 16,320 bytes and a 16-byte directory prefix,
the original capacity is floor((P − 16) / 48) = 339 entries. The compact
capacity is floor((P − 16) / 33) = 494 entries. A densely packed tree
of one million live entries requires 2,025 compact leaves, compared with
2,950 legacy leaves, excluding branch levels. Historical mode-0 branch
entries retain their 24-byte extent and maximum fanout of 679. Complete
canonical directory construction now emits mode-2 counted branches. The
builder retains one bounded leaf buffer. A point modification copies a
checked leaf and its affected ancestors. A page access still entails full
validation, including linear entry verification before binary search. The
decoder supports both leaf representations within the same tree.

### Counted branches and the live-rank invariant

Mode 2 adds an eight-byte inclusive cumulative live count to each existing
branch entry. The 32-byte entry binds the lower fence, complete qualified
child reference and the sum of live cardinalities through that child.
Its maximum fanout is floor((P − 16) / 32) = 509. The compact leaf stays
at 494 entries. One million live rows require four counted branches above
the compact leaves and one root, compared with three uncounted branches
and one root. The full dense construction therefore adds one 16 KiB page
without changing the two internal levels.

The exact count of a leaf is the number of checked non-tombstone entries.
For ordered disjoint child intervals, a branch count is the sum of child
counts. If a checked lookup traverses child j at a counted branch, the
sum through its preceding child is the number of live entries preceding
the entire selected subtree. Add that prefix at each descent and the
number of live preceding entries within the reached leaf. The result is
the exact zero-based live rank for the selected identity.

The encoded prefix must be nondecreasing, fit the proven child identity
interval and compose with the actual checked children. A zero-live child
may repeat the preceding prefix. A plausible root total can coexist with
incorrect siblings, so exact cardinality requires complete qualified
directory verification. A successful checked census can establish this
proof under the exact native file owner and registered RootEpoch. A
canonical construction and its checked publication lineage may supply
the corresponding successor proof. A reached lookup still verifies the
directory reference, selected child, RowId, count and row witness. A
missing proof retains the ordinary lookup and statement path. Append,
erasure, replacement and bounded path unions preserve the reached branch
mode and its exact live-count change. Existing mode-0 branches continue to
decode and retain their encoding through partial copies.

An admitted row-backed unary BIGINT exact-hit UPDATE can use that rank to
settle the work of preceding rows without traversing unrelated row payloads.
The bounded primary-key interval route also checks the increasing live
ranks of its matching rows before settling their encounter-order work.
General gapped segment placement, ordinal-select pagination, secondary
indexes and composite index domains beyond BIGINT pairs remain open.
[ADR 0091](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0091-v3-counted-row-directory.md) ·
[Order-statistic directory model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-order-statistic-row-directory.md).

Sources and refinement details are in the
[catalog tree model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-catalog-name-tree.md),
[table descriptor model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-table-descriptor.md),
[compact row-directory model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-compact-row-directory.md),
and [row cursor model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-row-cursor.md).

## 4.3 Typed row storage and overflow {#book_storage_rows}

@image html book-storage-geometry.svg "Figure 4.2. One logical identity relation, two physical placements."

[Open Figure 4.2 at full size](book-storage-geometry.svg)

A row-page payload binds the table and schema identities and contains a
slot directory followed by densely packed records. In the ordinary role the 24-byte
header precedes 20-byte slots with full RowId, version, offset and length.
Offsets and lengths are relative to the payload. Before returning a
record view, the decoder verifies strictly increasing RowIds, version
bounds, positive record lengths and contiguous coverage of the exact
payload extent. The one-based slot stored in the row directory then
identifies the matching record.

A packed row-page writer can use a relative-identity role with a 32-byte
header and six-byte slots under ADR 0077. All record versions on a page
must equal the page's birth generation, and their increasing RowIds must
fit in a checked 16-bit span from the first RowId. A slot stores a relative
RowId, offset and length, each in two bytes. Adding the relative value d to the validated initial identity
reconstructs the original RowId. The page-envelope birth provides the
complete row version. The writer
falls back to the ordinary slot geometry or flushes a valid private prefix
when the next RowId is outside the relative span. It retains the original
slot and maximum record size bounds. The 22 December retained measurement
manifest predates this role extension, whose native qualification requires
its own evidence. A page containing n admitted relative records saves 14n − 8 bytes of
slot and header metadata relative to the ordinary role. Record access
remains subject to the fixed extent, validated slot count and matching
directory witness.

### Four typed record modes

The GRC3 row record begins with an eight-byte prefix. The ordinary typed
stream encodes cells in schema order using explicit tags and scalar
representations. For example, NULL occupies one tag, BIGINT occupies a
tag and eight signed little-endian bytes, and inline TEXT contains a
tag, a four-byte length and its data bytes. Longer TEXT values have a
typed overflow reference. A record exceeding the row-page capacity
references an external copy of its encoded cell stream.

The packed table writer supports two additional modes for eligible
nonnullable BIGINT schemas. They preserve the ordinary logical byte
charge for each cell while reducing the physical record extent. Direct singleton
replacement retains its tagged encoder. Let C be the number of columns.

| Mode | Admission and extent |
| --- | --- |
| 0, tagged inline | Common inline typed stream, 8 + 9C bytes for a nonnullable BIGINT row |
| 1, external stream | 32-byte descriptor, with the typed stream in checked overflow pages |
| 2, signed compact | C at least 3, admitted inline width, every value in signed 32-bit range. Extent 8 + 4C |
| 3, signed narrow | C at least 8, admitted inline width, at most one value outside signed 16-bit range. Extent 8 + 2C + 8E, with E in {0, 1} |

In mode 3, the prefix identifies the one-based ordinal of an exceptional
column, or zero when every value fits the narrow representation. A zero
placeholder occupies the exceptional lane and the complete 64-bit
value follows the C narrow lanes. The decoder verifies the ordinal,
exact extent, placeholder and exceptional value domain before widening.
Every signed 16-bit lane denotes a valid BIGINT. A failed attempt at
narrowing affects only private scratch, and encoding proceeds through
the compact or tagged representation. Each attempt takes time linear
in C.

Losslessness follows from signed extension. For every integer v in
[−32,768, 32,767], encoding its canonical 16-bit pattern and extending
its sign to 64 bits reconstructs v. The corresponding argument for
mode 2 uses the signed 32-bit interval. Mode 3 encodes its optional
exceptional value in full, thus reconstructing every original cell
at its ordinal. The zero placeholder and explicit exception coordinate
enforce canonicality within the selected mode. This proves the carrier's
representation round trip under its admission conditions. Establishing
the row's identity additionally requires the page and mutation witnesses
for its table, schema, RowId and version.

For a fixed-width compact or narrow record, a checked direct projection
can reconstruct K requested ordinals in Θ(K) lane operations once the
shape and physical page have been validated. Native ARM64 narrowing
verifies the exact round trip, and decoding widens vector groups
with a scalar tail. Materializing a complete row requires Θ(C) work
and output space. Every carrier accounts for 9C logical BIGINT
cell bytes. The common logical row, cell and byte budgets
apply independently of physical compression.

### Packing geometry exercise

Suppose a complete homogeneous table has one million rows of 30
nonnullable BIGINT columns. If each row record has b bytes, the page
header has h bytes and each slot has s bytes, the number of records that
fit is

```text
capacity(b, h, s) = min(776, floor((16320 − h) / (b + s)))
record_pages(R)  = ceil(R / capacity(b, h, s))
```

The following calculations assume dense packing under the admitted
geometry, no stream overflow, and uniform record lengths.

| Record and slot modes | Record bytes | Records per page | Record pages | Record extent (MiB) |
| --- | ---: | ---: | ---: | ---: |
| Tagged, ordinary | 278 | 54 | 18,519 | 289.359 |
| 32-bit compact, ordinary | 128 | 110 | 9,091 | 142.047 |
| 32-bit compact, relative | 128 | 121 | 8,265 | 129.141 |
| 16-bit narrow, one exception, relative | 76 | 198 | 5,051 | 78.922 |
| 16-bit narrow, no exception, relative | 68 | 220 | 4,546 | 71.031 |

These estimates describe the geometry of record pages. Directory, catalog,
primary index, retained generations, Reserve pages and temporary WAL
storage contribute separately to the total storage footprint. Mixed
representations, fragmented identities and fallback paths can reduce
packing density. The empirical whole-file measurements in Section 4.10
capture these effects.

### Overflow ownership and bounded transfer

Inline TEXT accommodates up to 1,024 bytes, subject to any tighter
declared VARCHAR bound. The SQL TEXT limit is 1 MiB per value.
Larger encoded streams and out-of-line TEXT values ordinarily use an overflow
index comprising one validated leaf of chunk references. An eligible inline
record containing a large non-key TEXT cell can describe the contiguous
chunk run directly using its exact first qualified reference and length.
Each chunk remains independently checked. Whole-record overflow, external
primary keys and fragmented allocation use the indexed representation.
The owner is the exact tuple
(table, row, column, logical byte extent). An external cell stream
uses the reserved UINT32_MAX column witness. The chunk decoder
verifies the actual ordinal and the expected length at that ordinal
before copying bytes.

A chunk has a 40-byte role prefix, leaving 16,280 data bytes. For a
nonempty value of length L, the logical chunk count is ceil(L / 16,280).
A 1 MiB TEXT value requires 65 chunks and, on the ordinary indexed path,
one overflow index. A contiguous descriptor saves one 16 KiB index page. A
range read accesses the chunks intersecting its requested byte interval.
The reader checks the range and remaining output budget before deriving
addresses or allocating memory.

Under ADR 0072, a reader holding a native snapshot may combine up to eight
consecutive reached chunk pages into a private transfer. The window
includes only validated index references within the admitted snapshot
and remaining page budget. The decoder validates and accounts for each
logical chunk in increasing order before exposing its bytes. If a grouped
transfer fails, the reader discards the private window and resumes the
ordinary single-page read at the current admitted ordinal. Each reached
chunk incurs its charge once, and the value becomes available after
complete validation. Reading a contiguous 1 MiB TEXT value can therefore
require nine successful chunk transfers plus the index transfer. A
fragmented value may require 65 chunk transfers. In general, P reached
pages and L copied bytes entail O(P × B + L) work, including envelope
validation, with at most eight pages of private native read scratch in
addition to the validated index and owning output.

See the [typed row model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-row-values.md),
[compact record](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-compact-bigint-rows.md),
[narrow record](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-narrow-bigint-rows.md),
[relative slot](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-compact-row-page-slots.md)
and [overflow model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-overflow-leaf.md).
The [contiguous TEXT model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-contiguous-overflow.md)
specifies the new descriptor, range admission and graph ownership.

## 4.4 Column placement and analytical locality {#book_storage_columns}

A ROW table retains its rows in the delta. COLUMN and HYBRID accept writes
through the delta and support explicit consolidation. AUTO is reserved
and currently yields an unsupported-operation error. The logical column prefix is in RowId
encounter order. A physical column segment requires an admitted exact
coordinate schema and the storage planner's checked frame admission.
The original BIGINT modes and the mixed fixed-coordinate mode cover
nullable BIGINT, BOOLEAN, DATE, DECIMAL, temporal and interval values.
The mixed mode binds each reached column group to the declared schema type,
precision and coordinate domain. TEXT and REAL combinations retain the
row-backed placement. Other ineligible layouts can also retain physical
row records after logical consolidation.

An immutable column segment has a manifest bound to table, schema and
segment identities. A column directory maps logical slots to validated physical pages. A row witness supplies the RowId and row version for the
ordinal. An UPDATE to an admitted fully consolidated prefix can retain the
segment and install a newer record in the directory. All other ordinals
still resolve to the original values. The directory determines visibility
and the segment remains immutable. Full storage verification checks
every stored logical tile, including those now overridden by records.

Consider column A in Figure 4.2, whose signed values are (3, 4, 5).
The BIGINT block codec uses the order-preserving unsigned rank

```text
rank(v) = uint64(v) XOR 2^63
base    = minimum rank over valid lanes
delta_i = rank(v_i) − base
width   = bit_width(maximum delta)
```

Here `uint64(v)` is modular conversion to the unsigned domain. Flipping
the sign bit translates the signed order onto [0, 2^64 − 1]. In particular,
the rank of INT64_MIN is zero, the rank of −1 is 2^63 − 1, the rank of
zero is 2^63, and the rank of INT64_MAX is 2^64 − 1. Consequently, subtracting the minimum rank produces a nonnegative
difference and preserves comparisons within the block. The decoder checks each delta against the remaining
unsigned range before addition.

For A, the deltas are (0, 1, 2), so the width is two bits.
Column B contains a constant value and needs width zero.
For an admitted block of n rows, width w, and nullable indicator V
(equal to one when any lane is NULL), the canonical block extent is
`16 + V × ceil(n / 8) + ceil(n × w / 8)`.
The block for column A occupies 17 bytes and that for column B occupies
16 bytes. An all-NULL block has zero base, zero width and an all-zero
validity map. NULL lanes store zero delta. Minimum and maximum are
computed over valid lanes. The maximum width is 64 bits, and a validated
tile contains at most 256 rows.

An inclusive signed range maps to an equivalent interval of unsigned ranks.
A row qualifies precisely when its validity bit is set and its rank lies
within the interval. An interval covering the block's entire valid range
selects the validity mask. A disjoint interval produces an empty mask.
These deductions exploit validated block invariants to avoid unnecessary
value reconstruction while preserving the SQL NULL semantics, logical
work accounting and first-error contract. The scalar block codec defines
the result for every admissible width. Architecture-specific kernels
must establish equivalence to that definition.

### Tiling, witnesses and carriers

A tile contains up to 256 rows. A column group page holds up to seven
tiles of a single column. For a nonempty segment with R rows and C
columns, define

```text
T = ceil(R / 256)
G = ceil(T / 7)
t_final = ((T − 1) mod 7) + 1
```

For witness capacity W tiles per witness page, the exact number of
witness pages is

```text
(G − 1) × ceil(7 / W) + ceil(t_final / W)
```

Manifest mode zero uses W = 1. Modes one and two use W = 3 and admit
at most 768 rows per witness page. The mixed typed mode three selects
the corresponding canonical witness geometry by row count. Each witness is two full 64-bit
coordinates and each expanded page has a 40-byte role prefix.
A body containing 768 witnesses occupies 12,328 bytes and therefore fits
within P. Access to a logical ordinal verifies its immutable row witness
before any corresponding column values are read.

Modes zero and one use one physical column-group page per logical
column slot. Mode two admits at least four 1,792-row groups and an
exact nonnullable BIGINT schema of 8 through 32 columns. It uses
the same logical directory geometry with potentially shared physical
GCS3 carrier pages for adjacent encoded groups. A maximal fitting
adjacent prefix is packed in schema order within a single logical group,
radix leaf and segment owner. Every slot in a carrier's
declared span must refer to the exact same qualified physical image.
The physical mapping must be validated before the reader admits an
individual inner group and tile. Every subsequently accessed tile receives
its own validation. Parallel and scalar preparation share the logical
encoder outcome and produce the same successful packing geometry. Mode
three binds each group to its exact SQL schema type and allows the
established carrier geometry within its admitted shape. The complete
reached tile is validated against that type's domain, including validity
and declared precision.

A column prefix with one million rows and 30 columns has T = 3,907,
G = 559 and t_final = 1. Witness pages fall from 3,907 to 1,675.
The upper bound on the physical column-group pages remains
559 × 30 = 16,770 (262.031 MiB), even when packing achieves much
less. Wide or incompressible data may need the full count.
The checked plan uses this conservative upper bound before expensive
source traversal, and admits the actual prepared extent before
publication. One column projection can borrow only the reached
group and witness. Repeated reads can reuse checked immutable
frames tied to the same owner.

Encoding or validating the entire input has a lower bound of Ω(RC)
in cell work. Narrow projection or range
selection can avoid reconstructing skipped cells after satisfying
the checked block admission. Full scans still have to account
for actual visited bytes, requested output and SQL work. The
current placement and page-count constraints can decline segments
whose physical geometry is unfavorable, retaining row storage
under the same schema and logical consolidated prefix.

[ADR 0076](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0076-v3-retained-row-placement.md)
defines a further refinement for row-backed consolidation. Its
guarded transition uses an exact retained catalog checkpoint and
descriptor to change the consolidated prefix and physical revision while
sharing the previous row and index graph when the placement rule
still selects rows. Pure placement preserves logical contents, RowIds,
row versions and the logical table revision under ADR 0086.

The optional prepared consolidation profile admits incremental replacement of
dirty column groups under ADRs 0088 and 0096. It binds a checked predecessor
extent and dense live RowIds, an admitted fixed-coordinate schema of at most
32 columns and at most eight dirty 1,792-row groups. Dirty groups contain record
overlays, newly appended positions or an extended partial prior group. Clean
groups and unaffected directory subtrees retain their qualified page references.
The writer emits dirty witness and column pages, changes only the affected
row-record locators and publishes one new immutable manifest. A full ordered
checked traversal validates the reached clean tiles, typed domains, canonical
row byte charges and witnesses. The dense nonnullable BIGINT path retains its
native scratch and worker callback. Nullable BIGINT and mixed exact-coordinate
types use signed coordinate lanes and a per-row canonical validity word.
DECIMAL scale, temporal precision and interval qualifiers retain the declared
schema's checked interpretation. Only dirty cells require owning row
reconstruction and new group encoding. For `D` dirty groups and `C` columns
this part costs `O(D × 1792 × C)`, in addition to the retained locator and
typed tile validation scan and changed tree paths. Private scratch holds at
most `8D × 1792 × (C+2)` bytes for mixed coordinates and at most
`8D × 1792 × (C+1)` for the dense nonnullable BIGINT profile. An incompatible geometry
can retain full staged consolidation with canonical new versions. The
ordinary path remains available for fragmented identities and other
unadmitted shapes. Mixed UPDATE placement and adaptive background
consolidation remain separate refinements.
[Incremental group model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-incremental-column-groups.md).

See the [durable BIGINT segment model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-durable-column-segments.md),
[block codec model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/bigint-column-block.md),
and [consolidation model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-paged-consolidation.md).

## 4.5 Primary index and checked point access {#book_storage_index}

A populated table with an admitted single-column or two-BIGINT primary key
persists an ordered index tree. Its leaves map typed keys to stable RowIds, and its
branch lower fences identify children of strictly decreasing height.
The index is bound to the table identity, schema version and key type.
Each key is compared according to the SQL type's admitted ordering. BIGINT uses signed
order, finite REAL normalizes the two signs of zero for key identity,
TEXT uses unsigned byte lexicographic order, and temporal and decimal
types use their checked coordinates and exact comparison rules.

Each key cell is nonnull, and its logical identity is established before
encoding. An index hit resolves the RowId through the row directory of
the same retained generation and verifies the row's witness and typed
key, establishing the correspondence across the two page trees. A leaf
miss may require verifying the relevant directory and rows before the
SQL executor can establish absence. Cold open, first hit, first miss
and a repeated hit using retained validation evidence have distinct
costs and measurement boundaries.

Long TEXT keys above 4,054 bytes use external key descriptors bound
to the same overflow value owner. During a comparison, the reader
checks the required chunks in order and terminates at the decisive byte or
length. Each key occupies at most 1 MiB, represented by at most 65 data
chunks. Comparing two external keys may therefore require two overflow
index images and 130 chunk reads, including the case of keys with equal
prefixes throughout the reached chunks. Full graph verification consumes
the complete external keys and verifies their correspondence to the rows.

Both the index and directory have a height bound of 32. Let
h_i and h_d be the actual root-to-leaf page counts, and m_j
the slot count on a reached index node j. An admitted point traversal performs at most h_i + h_d node reads
across the two trees, plus the selected value pages. Within each index
node, routing takes O(log(m_j + 1)) comparisons following full validation
of the node geometry and ordering. Node validation itself requires
O(m_j) adjacent-key comparisons. Each comparison contributes the cost
of the compared bytes and any overflow reads. Given termination of each
reader call, the constant height bound limits one index lookup to 33
node reads.

Sorted input admits bounded ordered construction. A strictly increasing
prefix establishes uniqueness under the typed ordering using only the
previous key. If inversion
occurs, the ordinary bounded sorting path replays the source
and checks adjacent keys by the same typed comparator. Duplicate detection, frame and table limits, and any spill I/O remain
part of the writer cost. A composite primary key stores its declared
tuple order in the schema. The compound-key verifier applies this order
during writes and physical validation.

ADR 0095 admits a physical index for exactly two nonnullable BIGINT primary-key
members in their declared schema tuple order. Its leaf and branch nodes use
the existing primary-index page kind, slot structure and bounded height,
with mode 3, type tag 13, version 3 and tuple degree 2. A key contributes two
explicit little-endian 64-bit signed coordinates, compared lexicographically
in the declared order. The existing row directory remains the locator
authority. Each hit resolves and checks both typed key coordinates under
the same retained generation. The column projection and equality binding
must satisfy the exact admitted shape and work guard. An unproved miss
checks the directory and live rows in O(N) row visits. A complete proof for
the current owner can establish absence after the index probe when the
original resource limits admit that work.

Full logical replacement rebuilds the checked tuple tree and
atomically publishes its root with the row directory. Pure physical placement
retains its key identity. Existing compound schemas with a null index remain
readable with ordinary checked uniqueness and acquire a tree when their
logical replacement satisfies admission. An eligible single-row DELETE or
UPDATE can copy just the affected directory and index paths. A same-key
UPDATE retains the index. General multi-row composite edits, prefix and
range probes, broader tuple domains and secondary indexes remain open.
[Physical pair index](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-bigint-pair-primary-index.md) ·
[Checked paths and absence](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-pair-index-refinement.md) ·
[Pair publication](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-pair-publication-witness.md).

Cold native catalog verification retains at most one checked unary BIGINT
index page per active lookup depth. Each row still proves its membership
through the ordinary checked point lookup and settles the same logical
page-read charge. The admitted exact monotone sequence can additionally
demonstrate coverage of every index leaf slot, completing index closure
within the original census. A speculative coverage decline retains the
ordinary final index walk. External and other key carriers follow their
ordinary validation contracts. The refinement removes repeated physical
read and body-validation work under one immutable owner. It preserves
the complete row and locator checks and the durable index format.
[Checked catalog census](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-catalog-census-reuse.md).

See the [index model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3_primary_index.md),
[ordered index construction](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-ordered-primary-index-build.md)
and [compound key comparison](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/composite-primary-key.md).

## 4.6 Transactions and publication semantics {#book_storage_transactions}

A Database exposes the immutable committed catalog to readers. A
Transaction begins with a pinned snapshot and its reads observe its own
accepted changes. Statement failure discards that statement's private
candidate and preserves the effects of earlier successful statements. A rollback
or destruction of an unfinished transaction releases the private changes
and pinned snapshot without issuing a compensating WAL transaction.

A durable transaction retains the exact registered root and its admitted
metadata checkpoint. It may keep a bounded sparse private write set or
stream changed tables through quota-bounded unlinked files. Each statement evaluates against the retained root or the transaction's
previous accepted private owner. Successful evaluation installs the
complete private view only after binding, value, key and quota checks
have completed. The private staging file or detached row buffer belongs
exclusively to this preparation phase. A rejected transfer releases the
partially prepared candidate. When a staging error competes with an
independent SQL diagnostic, the mutation evaluator preserves the
specified diagnostic priority.

### Dependency revalidation and the merge

Write transactions conservatively record the table names observed during
evaluation, including observations arising from failed database-dependent
statements. The dependency set may contain up to 256 names. At commit,
the writer acquires exclusive write authority, validates each observed
table's current identity and revision or expected absence, and checks
the logical resource accounting of the merged catalog.

Let C_g denote the catalog pinned at transaction start and C_h the
current catalog at commit time. Let D be the observed dependency names, W the written
names, and T the private table replacements accepted by the transaction.
Define revision_m(x) as the exact observed table identity and revision
in catalog C_m, or the absence marker. The conservative table guard is

```text
for every x in D: revision_g(x) = revision_h(x)
```

Once dependency validation and merged resource admission succeed,
the proposed catalog is C_h with the entries for names in W replaced
by their corresponding private entries in T. The write authority
prepares a single target generation from this merged map.

The equation characterizes disjoint rebasing. If two writers begin at the
same snapshot, observe disjoint name sets and modify only their respective
sets, the first commit preserves the dependency revisions of the second.
Both transactions may commit in succession, subject to the remaining
admission conditions. If both depend on a table changed by the first
commit, even when they update different rows, the conservative revision
test fails. A conflict closes the rejected write transaction. Readers retain
their original snapshots throughout. A read-only commit releases its
context without issuing a new generation.

Pure placement preserves logical revisions. For eligible file-backed
BIGINT primary-key UPDATE and DELETE histories, validation can use
original row identities, versions and values, together with the continued
absence of every enumerated missing key. The current input must still fit
each statement's work allowance. Other predicates retain table validation.

The default group policy detects overlapping prospective writers. The
explicit group option uses a fixed collection policy. Both use a single
leader to publish up to eight compatible requests with at most 64 disjoint
observed table and key pairs, including absences. A group with erasures
changes only one row-backed table. Incompatible groups return to individual
commit validation.
[Bounded predicates](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-bounded-predicate-validation.md) ·
[Erasure](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-bounded-erasure-rebase.md) ·
[Group publication](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-bounded-group-commit.md) ·
[Automatic admission](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-automatic-group-admission.md).

ADR 0094 extends the admitted exact-hit sparse UPDATE refinement across
disjoint independent table/key pairs and independently changed membership.
The private overlay retains the original statement work bound; the current
live count must lie within the intersection of those bounds. Each selected
original and current key, RowId, version and complete value must agree
under its exact retained owner. Schema, placement and other metadata
guards remain authoritative. Encounter-rank evidence is invalidated when
its source directory changes. A successful group constructs one catalog and
root through the existing file authority, staging the changed per-table
directory paths and descriptors. Ineligible shapes and definite sparse
rejection retain the ordinary commit route.
[Exact-hit row-version model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-row-version-validation.md).

### Worked concurrent transaction schedule

Consider a fresh database containing the table
`accounts (id BIGINT PRIMARY KEY, balance BIGINT NOT NULL)` and a single
row with key 1 and balance 10. Transactions T1 and T2 begin from the same
committed generation through the same open database. The following
schedule illustrates dependency conflict.

| Event | T1 sees | T2 sees | Published balance |
| --- | ---: | ---: | ---: |
| Both transactions begin | 10 | 10 | 10 |
| T1 accepts an UPDATE to 20 | 20 | 10 | 10 |
| T2 accepts an UPDATE to 30 | 20 | 30 | 10 |
| T1 commits successfully | closed | 30 | 20 |
| T2 attempts commit | closed | conflict, closed | 20 |
| New read transaction | 20 | — | 20 |

Both private updates preserve the key and stable RowId. T1's acknowledged
write advances both the table revision and the version of row 1. T2's
dependency fails both the table and row checks despite successful private execution.
A retry begins from a newly acquired committed snapshot. A read-only
transaction retaining the earlier healthy root can continue to return
balance 10 after T1 commits.

### Building a private successor

A general mutation transforms the reached rows, validates key ordering
and prepares new row pages, column segments, directories and descriptors.
An admitted point mutation may copy only affected, validated ancestor
paths and one replacement record or tombstone when its old row, key,
placement and resource limits satisfy the modeled conditions. A DELETE can install
the directory tombstone and repaired index in the same commit.
An INSERT assigns a stable successor RowId and includes the resulting
high-water mark and key coordinates in the same plan. A successor
catalog may share immutable table owners and pages with its predecessor.

Both strategies prepare the target root and complete after-images
privately. Large plans may retain a bounded resident prefix or tail
together with an unlinked, quota-bounded staging file. Small plans may
retain immutable resident images. Commit borrows the prepared image
owner throughout the synchronous operation. The prepared SQL publication
token and root epoch exist before the WAL is armed, allowing final
publication without an additional fallible allocation. Preparation
failure preserves the committed state.

See the [client transaction contract](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/client-semantics-v1.md#snapshots-and-commits),
[private paged SQL model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-private-paged-sql.md),
[bounded keyed write set](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-sparse-transaction-write-set.md),
[mutation transformation](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-paged-mutation-transform.md)
and [publication model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-public-sql-publication.md).

## 4.7 Redo, crash cuts and recovery {#book_storage_wal}

@image html book-storage-commit.svg "Figure 4.3. Mirrored durable acknowledgment and error transitions."

[Open Figure 4.3 at full size](book-storage-commit.svg)

The ordinary full-image WAL represents at most one pending redo transaction. A complete wire
stream comprises a 128-byte header binding the base and target anchors
to one database identity, distinct frames ordered by physical address,
and a 32-byte footer binding the target generation, frame count and
ordered-stream checksum. Each logical frame contains a 24-byte prefix with
its physical page ID, birth and checksum, followed by a complete
16 KiB after-image. The checksum domains are distinct.
Every target image's envelope matches its qualified destination.

For F frames, the ordinary WAL length and logical quota charge are

```text
WAL_bytes(F) = 128 + F × (24 + 16384) + 32
             = 160 + 16408 × F
```

Three frames occupy 49,384 bytes. The default 1 GiB WAL quota
admits at most floor((1,073,741,824 − 160) / 16,408) = 65,440
frames. Admission verifies arithmetic and resource limits, including the successor
generation and both file extents, before arming the WAL. The frame
sequence includes every new tail ID, including any canonical Reserve
credit. Existing addresses
can be framed only with the checked allocator permission
described in the next section. Small admitted alternating commits may use
compact resident framing under ADR 0078. Each stored frame retains its
24-byte prefix, complete 64-byte page header and declared payload. The
logical full frame is reconstructed with its exact zero suffix. The
physical WAL length is `160 + sum(24 + 64 + payload_size)` while the
logical quota, complete frame checksum, ordered footer and full page
installation retain their ordinary contract. The mode binds the exact
stored extent in the checked header and restricts the selection to at
most 32 frames with at least one page of savings. See the
[compact resident model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-compact-resident-wal.md).

The optional installed-prefix profile adds a checked retention discriminator
and aligns each of at most eight complete records to a 16 KiB boundary.
Both physical and logical cumulative bytes are limited to 1 MiB. The
newest acknowledged generation has fully synchronized home after-images
and parity anchor. WAL retirement is decoupled from each small commit,
but remains synchronized at explicit checkpoint or capacity pressure.
Recovery validates the consecutive records, zero padding, exact base
binding and credit authority before applying the newest complete record.
See [ADR 0081](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0081-v3-retained-redo-prefix.md).

### Inductive invariant in the mirrored profile

Suppose a healthy generation g has two matching valid anchors, a
validated committed root, a stable main-file extent and an empty WAL.
The writer prepares a valid successor g + 1 and establishes that its
page writes preserve all reader-visible base content. The protocol
executes the following sequence.

1. Complete target and allocation admission, including any pending
   empty-WAL descriptor synchronization.
2. Arm, write the complete WAL and synchronize it.
3. Apply the full after-images to main and install and synchronize
   the first target anchor.
4. Install and synchronize the other target anchor.
5. Truncate and synchronize the WAL, then publish the acknowledged
   SQL generation.

Because main-file installation follows synchronization of the complete
redo stream, every partially installed page has an authoritative
replacement in the WAL. Following replacement of the first anchor,
its peer remains the admitted base or target witness. After both anchor
synchronizations, the anchors identify the same target. WAL retirement
follows these barriers. Given the native synchronization and atomic
admission premises, the clean acknowledged state again has matching
anchors, a validated selected root, a stable extent and an empty WAL.
Each acknowledged transition thus preserves the checkpoint invariant.

Rejection before arming the WAL preserves the committed state and the
private retry contract. After arming, any returned write, synchronization
or allocation failure at an armed boundary marks the owner as poisoned
and returns `indeterminate`. Reconciliation and retry require closing
and successfully reopening a poisoned file. The implementation preserves
this error code even if allocation of the diagnostic string fails.
Definite rollback and uncertain durable installation therefore have
distinct error outcomes.

The macOS backend requests full file synchronization using
`F_FULLFSYNC`. Process interruption and injected-error tests exercise the modeled ordering
and recovery outcomes. The behavior of the storage device during physical
power loss requires separate platform qualification.

### Classifying mirrored persistent state during open

Interruption at different stages may leave two base anchors, a split
base/target pair or two target anchors, with different extents of the WAL.
The recovery owner locks the files and verifies the persistent state
before authorizing replay.

| Observable state | Admission and recovery authority |
| --- | --- |
| Empty or absent WAL | Require matching valid anchors, stable exact extent and checked selected root boundary. Open that generation. |
| Admitted incomplete WAL | A short header or a complete admitted header declaring a longer extent requires two matching valid base anchors and checked base extent and root. Retire only after that admission. |
| Complete WAL | Require at least one valid anchor matching base or target and every other valid anchor matching one of them. Validate exact header, frames, checksum, footer, allocation proof, observed main extent and successor root overlay before applying any images. |
| Malformed complete WAL or incompatible valid anchors | Preserve rejected bytes and return a checked failure. |
| Two invalid anchors, or one invalid anchor without complete redo | Checked rejection. |

A complete, bound WAL may repair one damaged anchor. Damage to both
anchors removes the independent main-file witness required for replay.
Admission rejects earlier main-file envelopes before inspecting the
WAL. Open validates the selected root boundary and SQL catalog metadata.
Descendants are validated on access or during an explicit complete
traversal, so a corruption error may arise at a subsequently accessed
page after successful lazy opening.

### Why replay is idempotent on an admitted transaction

Let S be the set of checked destinations and A_i the corresponding
canonical complete after-image for destination i. The application
function defines `apply(M)[i] = A_i` for i in S and preserves every
other admitted main-file coordinate. The distinctness of S and exact binding to the target
ensure that applying any installed prefix followed by the complete
redo has the same page images as applying the complete redo once.
Repeated complete application therefore yields identical images at every
destination. The anchor steps install the same qualified target, and
the final stable WAL is empty.

This argument relies on validation against the actual base or target
authority and checks before installation. It explains why recovery
can resume after torn or already completed home writes and anchor
steps. Write authority requires the complete admission proof, including
allocation, binding, frame and footer checks.

### Alternating anchor protocol

[ADR 0075](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0075-v3-alternating-durable-anchors.md)
defines the alternating mode alongside the mirrored protocol.
Ordinary SQL publications use alternating anchors. The mode binds the
anchor, WAL header and RootSet, with the original mirrored recovery
authority for complete redo. The earlier accepted alternating-placement
campaign measures this transition. Physical-media durability and
the pinned protected performance environment remain separate obligations.

The anchor tuple becomes `A_g = (generation, high_water, identity, root,
mode)`. Mode zero preserves the canonical mirrored wire bytes. Mode
one adds an exact predecessor descriptor to the checked RootSet.
Its generation is g − 1 and its identity matches the target's.
It records the predecessor's whole extent and anchor mode alongside
the qualified root. For generation one the implied predecessor is
the canonical empty mode-zero generation. The anchor uses byte 68
for mode, the WAL header uses bytes 108 and 109 for base and target
modes, and the RootSet uses byte 66 and a checked predecessor suffix.

Let s(g) = g mod 2. A stable pair is either an equal valid pair or,
for the alternating case, the pair in which the higher anchor A_g
occupies slot s(g) and the other anchor equals its exact persisted
predecessor A_(g−1). An unequal pair requires the existing WAL sidecar. A peer with an invalid
descriptor, unrelated identity, nonadjacent generation or incorrect parity
fails admission. The current extent and checked root boundary must
match A_g. The historical witness confirms the predecessor's
coordinates while the selected higher root supplies SQL authority.
Retain the WAL sidecar with the main file when copying or moving a
closed database with this unequal pair, including its zero-length WAL.
An incomplete WAL header that reaches its complete descriptor binds
to the exact selected base anchor before the recovery owner retires it.

For ordinary alternating redo, complete synchronized redo precedes home-file
writes. For a target at generation g + 1, the writer installs the
after-images and one target anchor at slot s(g+1), synchronizes the main
file, then retires and synchronizes the WAL. Since
s(g+1) differs from s(g), the previously selected base remains
in the other slot. With a mirrored base either slot was an exact
base witness before the write. Thus the expected new pair has the
exact target and base at their respective parity slots. The target
RootSet's exact predecessor must match the admitted WAL base.
Under the stated participant, wire-format and native synchronization
premises, this transition preserves the alternating checkpoint invariant. The target still becomes visible only after acknowledged
WAL retirement.

Admission of complete redo requires an exact base or target anchor and
the established allocation, extent and overlay proofs. The one additional
permitted peer is the alternating base's exact persisted predecessor
in the other slot when the base anchor is present at its parity
slot. A qualified predecessor RootSet reuse may have replaced that
older physical address. Recovery checks the complete base's witness
and the exact redo authority before allowing this case. Full replay
repairs the stale or invalid slot first, synchronizes both target
anchors in the ordinary two-copy recovery sequence, retires the WAL
and establishes an equal valid target pair.

This transition eliminates one 16 KiB anchor write and one full main-file
synchronization per ordinary alternating commit, reducing the number of
mandatory full file synchronization requests from four to three. Recovery
retains the two-copy repair. The O(FB) frame transfer cost and
the deferred empty-WAL synchronization obligations still apply. The
native fault fixtures verify modeled interruption boundaries, recovery
and error outcomes. The accepted campaigns separately quantify durable
timing and process-attributed resource use.

See the [alternating anchor operational model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-alternating-durable-anchors.md).

### Optional deferred home checkpoint

[ADR 0093](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0093-v3-deferred-home-checkpoint.md)
adds an optional publication mode with WAL discriminator 4. Every record
describes one exact alternating successor, strictly consecutive fresh frame
destinations and a final RootSet. Both the base and target have empty
allocation credits and ledgers. The mode binds a single exclusive writer,
main-file descriptor, sidecar descriptor and current logical epoch.
The admitted prefix is bounded by eight complete records and one MiB of
checked logical and padded stored extent. Compatible records share one
immutable original base. The existing synchronous redo and COW paths
retain their other admission domains.

For a new record, write and fully synchronize its complete redo. Transfer
all fresh home images synchronously through the checked main transport.
Only then may the writer publish the new immutable logical epoch and
acknowledge the commit. The main anchors and full main-file synchronization
remain deferred, while the durable redo covers every acknowledged fresh
page. Readers resolve pages in the existing main-file owner. A reached
incompatible publication or exhausted prefix boundary first settles the
pending home checkpoint. Explicit checkpoint writes one or two ordered
anchors as required, synchronizes, then retires and synchronizes the WAL.
A close without checkpoint releases descriptors, leaving the complete
synchronized redo authority for reopen. Failed post-arm writes yield the
ordinary indeterminate outcome; unsettled checkpoint failures block
new arms until retry has settled their obligation.

Recovery admits the exact original base and all complete records in the
checked consecutive prefix, with at most one compatible incomplete
suffix. It compares every record with its exact predecessor and target,
checks frame bounds, role geometry, checksums and the surviving permitted anchor and any valid peer,
and validates all target root boundaries through an overlay of the
unchanged original base and the admitted redo records. The main file may
retain only part of its newer fresh extent. Replaying all complete records
in order and settling the final mirrored anchors establishes the recovered
target. The durability argument requires complete synchronized redo,
preservation of the original base and exact ordered checkpoint barriers.
A device-level post-sync loss qualification and background scheduling are
further obligations.
[Deferred home checkpoint model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-deferred-home-checkpoint.md).

ADR 0103 selects the existing small bounded redo profiles automatically for
admitted public SQL operations. The exact prefix, quota and recovery guards
remain authoritative. Explicit retained-redo, sealed-tail and COW preferences
take precedence. The broader deferred preference continues to control
retirement of a fully installed fallback record. The public option
`enable_small_deferred_commit` controls automatic small-profile selection.

### Deferred retirement of a synchronized home publication

ADR 0097 extends the optional deferred checkpoint preference to the
existing installed-prefix and fully synchronized fallback transports. Each
fallback finishes its prescribed home synchronization before acknowledgement.
With a single installed fallback record, explicit checkpoint or the next
arm first retires and synchronizes the sidecar. A returned retirement error
preserves the pending obligation and prevents a new generation from arming.
The home epoch stays visible. Alternating ordinary and COW fallback
acknowledgement requests WAL and main synchronization, while its checkpoint
requests one WAL synchronization. The combined boundary retains the same
barriers. Compatible mode-1 records may share one retirement within the
existing eight-record and one-MiB limits. Recovery retains the existing
wire authorities and their native synchronization assumptions.
[Installed redo retirement model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-installed-redo-retirement.md).

### Prepared fresh-tail intent and metadata-only COW

Two optional intent modes avoid duplicated full page images when
every prepared target page occupies the strict fresh tail above the
checked base high water. The final image is the target RootSet at the
last address, and both base and target have empty Reserve credit and
allocator ledger sets. The original complete logical WAL quota remains
authoritative. The sealed mode of ADR 0084 synchronizes the prepared
intent, full tail, separate commit seal, target anchor and marker
retirement in five ordered requests.

With `enable_cow_commit`, ADR 0087 permits a 160-byte metadata-only
prepared marker. The checked WAL publication discriminator at byte 111
has value three. The 128-byte header binds the exact base and target
anchors. The 32-byte footer binds generation, frame count and ordered
digest over the virtual complete frames. The writer synchronizes the
marker, writes the fresh data and target parity anchor followed by a
common main-file synchronization, then retires and synchronizes the
marker. Thus one admitted commit requests WAL, main and WAL full
synchronization and transfers the data images only to the main file.
Acknowledgment follows the last successful request. An ineligible
placement keeps its existing complete or other admitted transport.

Recovery of a complete prepared COW marker requires the exact untouched
base parity anchor, checked base boundary and extent, and a permitted
other slot. A complete canonical tail with matching ordered digest
and checked target RootSet permits roll-forward. A short tail or one
whose reached content fails its provisional checks permits restoration
of the permitted peer and truncation to the exact base extent. Reached
read errors, contradictory base state and unrelated valid peers reject.
Both repair modes preserve the base until the armed repair succeeds.
The empty-WAL mode continues to require the strict valid anchor pair
and exact extent. These guards prevent a corrupted acknowledged target
from invoking the provisional rollback authority. A group commit may
use the COW profile when its complete combined plan independently
admits the same fresh-tail conditions.

See the [sealed tail intent model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-tail-intent.md)
and the [metadata-only COW model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-cow-intent.md).

### Transfer granularity and synchronization cost

With F frames of B bytes, validation and transfer work is O(FB).
The ordinary writer borrows complete images and writes ordered frame
prefixes in groups of up to eight. Inspection and replay use up to
four frames in an ordinary read window. Large staged plans can
use a 32-frame window with shared private transport storage.
Each grouped main-file write contains only consecutive physical IDs,
so a contiguous window can use one transfer while fragmented destinations
may require several. On a grouped-read failure, the reader resolves the
ordinary-sized windows and individual frames in encounter order.
Installation processes the validated prefix before reporting a later
failure, preserving the precedence of any earlier prefix transfer error.

The fixed publication barriers remain part of the end-to-end
write latency. Creating the WAL path and synchronizing its
containing directory establish the sidecar namespace binding.
An existing empty WAL and checked stable main can defer
the exact locked WAL descriptor's empty-file synchronization
until the first otherwise admitted commit under ADR 0071.
Directory synchronization still occurs during open. Failure of the deferred synchronization is definite and retryable
because the WAL is still unarmed. New sidecars,
incomplete WAL retirement and complete redo retain their required
synchronization. Therefore cold open and the first write
after reopen have different measured boundaries.

See the [wire and recovery specification](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/storage-v3.md),
[bulk transfer model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-bulk-commit-transfer.md),
[file foundation model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-file-foundation.md),
and [Darwin synchronization model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/macos-sync.md).

## 4.8 Snapshot lifetimes, reuse and concurrency {#book_storage_epochs}

A retained root epoch includes immutable anchor and RootSet coordinates.
The exclusive file owner maintains a registry of up to 4,096 live
generations, including the current generation and any prepared
successor. Registry records are
weak references. A reader or publication owner retains the corresponding
strong reference. Metadata acquisition verifies the registered control block and file
identity, establishing authority through the exact owner. Releasing the last strong owner expires that registry
entry and permits a later registry admission to reclaim its slot.

At the physical boundary, the page cache also qualifies a page by its
file identity, ID and birth. A raw page pin owns immutable bytes and
may outlive the file. The default cache has 64 page frames and the
owner admits up to 256 raw page pins. Older root pins and raw page pins constrain physical reuse. File and SQL
snapshot ownership have lifetimes independent of the originating Database
handle.

### Safe address reuse

Fresh tail allocation issues pages above the admitted base high-water.
The current allocator also has two checked forms of reuse.

- A RootSet can name up to 256 ordered Reserve credits. Allocation
  consumes admitted credits with a fresh birth and updates the exact
  successor credit list. A Reserve page is ineligible as a typed
  content reference.
- The immediate predecessor RootSet is eligible for reuse exclusively
  as a new RootSet under the checked predecessor reference, root
  registry floor and raw-pin guards. Its base RootSet remains intact
  while the new generation is installed.

Explicit @ref glifistore::Database::reclaim_pages certifies a range of
unreachable pages. Maintenance requires the release of all older root
pins and raw page pins. It traverses the actual base graph, protecting
the base RootSet, its predecessor witness and all current Reserve
addresses, then selects a bounded, ascending set of unreachable addresses. Pages hidden by a newer row override remain
protected when the segment manifest still reaches them.

Let E be the exposed address range [1, H]. Let L be the physical IDs
reached by the checked base graph, including the separately protected
RootSet, predecessor witness and Reserve identities. Maintenance
chooses candidates from E ∖ L. If the reachability and participant
guards hold, installing a canonical Reserve image at such a candidate
preserves all live content. The checked base graph establishes absence
independently of the candidate's existing bytes.
Live maintenance can reuse its private, exact-owner selection proof at
commit admission, after verifying the actual base anchor, complete RootSet,
and reclaimed frame sequence. Raw submissions and recovery keep the
independent graph check. See [ADR 0080](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0080-v3-reuse-live-reclamation-census.md).
An independent replay proof verifies the same exclusion before applying
a reclamation WAL. Successful maintenance publishes the logical catalog
with additional allocator credits while preserving the committed
high-water mark.

The exclusive native file owner can also retain four bounded table
subgraph witnesses through disjoint successful publications. Each witness
is created by a complete typed table walk and records the exact file and
qualified table descriptor, physical IDs reached below the descriptor and
the original logical read count. A subsequent maintenance operation
checks the actual catalog and descriptor edges and the current root and
credit exclusions. An exact unchanged witness contributes its complete
occupied set and its original logical page-read charge. A publication
that replaces a cached physical address invalidates every intersecting
witness before target adoption. Missing, invalidated, oversized or
otherwise unadmitted witnesses require the ordinary independent typed walk.
The proof never crosses a native owner lifetime or recovery, and raw
maintenance submissions retain the ordinary graph check.
[ADR 0092](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0092-v3-incremental-reachability.md) ·
[Incremental reachability model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-incremental-reachability.md).

The current profile bounds maintenance to 67,108,864 physical page IDs
and 4,194,304 checked page reads. For H at most 131,072, one 16 KiB
bitmap covers the address domain. Larger extents use at most 16
contiguous bands with private staged ID windows and bounded bitmap
processing. Each staged ID page is written and read once. The
private census file is limited to 16 MiB, with up to 256 KiB of
append windows, 512 KiB of bitmap and one 16 KiB transfer page,
apart from the typed graph traversal. This bounds the auxiliary space independently of a bitmap covering
the complete physical address space. Optional unchanged-table witnesses
are independently capped at 32,768 successful reads per witness, with
four retained 128 KiB address arrays and one additional capture. Their
capture is admitted for tables with RowId high water of at least 4,096.
Reclamation and future reusable-space and
retirement trees have different operational profiles. General
automatic reclamation and extent compaction remain open.

### Physical release after a checked checkpoint

@ref glifistore::Database::release_unreachable_space is a separate explicit
maintenance operation. The serialized owner first settles deferred publication.
Under exclusive maintenance ownership, the owner verifies both durable
anchors, revisits each retained catalog graph independently and protects
root records, predecessor references and existing Reserve coordinates. Older
reader epochs and raw pins block the operation. Only the complement of the
protected union can be submitted as maximal contiguous intervals to the
native sparse backend. A nonempty successful release includes a full main
synchronization. An interruption can leave some dead ranges sparse while
preserving the chosen generation and its recovery authority.

[ADR 0108](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0108-v3-unreachable-space-release.md)
and the [maintenance model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-unreachable-space-release.md)
separate three results. Logical extent stays fixed. The return value counts
submitted addresses, even if a range was already sparse. Actual allocation
comes from the filesystem. The ordinary reclamation transaction continues
to own Reserve certification. The release grants no permission to overwrite
an old address. The [native record](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/README.md)
and [paired results](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/results.md)
keep allocation, checkpoint, residency and exact reopen boundaries distinct.
Persistent retirement ordering and relocation for extent compaction remain open.

### Overlapping immutable reads and durable transport

@image html book-storage-overlap.svg "Figure 4.4. File gate and the admitted read/transport overlap window."

[Open Figure 4.4 at full size](book-storage-overlap.svg)

The database writer holds the writer mutex throughout preparation,
optional transport overlap, error handling and publication. A
shared/exclusive file metadata gate protects file state. Reader lanes
acquire shared gate access while retaining their validated immutable
epochs and disjoint scratch storage. The writer initially acquires the
exclusive gate and may temporarily release it for an admitted physical
transfer, retaining the writer mutex throughout.

Let H_g be the base high water. Each readable earlier epoch has high
water at most H_g. A fresh tail ID t satisfies t > H_g, placing its address
outside the content admitted by those epochs. Anchor updates are compatible with retained snapshots because those
snapshots resolve their own immutable root coordinates. WAL access
uses its own locked descriptor.

For the additional admitted predecessor RootSet reuse, the registry
and raw-pin guards exclude every readable epoch at or below its
birth. The writer verifies the exact retired incarnation and retains an immutable
claim throughout the transfer. A malformed reference encountered at that
address receives the specified old-envelope diagnostic. Expired epochs
below the established horizon are permanently unavailable to new readers.
Consequently, the disjointness argument extends to this qualified reused
address. General credit or reclamation writes
retain the ordinary exclusive gate through transport.

Throughout the transport window, the published anchor, root, registry and
clean-cache metadata remain stable, permitting shared readers to continue
through their retained root. The writer reacquires the exclusive gate
before adopting the prepared successor or marking terminal poison.
Following acknowledgment, new readers can acquire the new generation.
An armed error preserves the previous publication and requires recovery.
Results from reads completed on the prior root remain valid, while calls
observing terminal poison reject according to the reopen contract.

Reader acquisition and execution have bounded lanes, publication hazard
slots and snapshot admission. Fairness, lock-free operation at the database
boundary and a wall-clock bound on I/O remain open verification obligations.
The refinement expands the admitted schedule and can reduce waiting time
while preserving the O(FB) transfer work, frame bytes and synchronization
order.

See the [file owner model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-file-root-ownership.md),
[root registry](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-root-epochs.md),
[RootSet retirement](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-root-set-retirement.md),
[reclamation](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-page-reclamation.md),
and [durable overlap](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-durable-read-overlap.md).

## 4.9 Cost model and operating bounds {#book_storage_costs}

A storage cost model distinguishes logical data traversal, physical page
access and result bytes. CPU work, staging I/O, retained file extent and
synchronization latency are independent components. The asymptotic bounds
below parameterize the admitted implementation, including dimensions
subject to explicit ceilings.

| Operation | Time/work | Auxiliary space and I/O |
| --- | --- | --- |
| Decode one row of C cells and L copied variable bytes | O(C + L + PB), with P reached pages | Owning row, checked page scratch, bounded overflow window. |
| Dense direct column projection after shape admission | O(K) lane reconstruction for K requested ordinals | Checked group or row carrier and output. Account separately for full page checks. |
| Indexed hit | Tree-node checks and typed comparison bytes, including external key reads, plus selected row | One index path traversal, directory traversal, reached value pages and bounded fence scratch. |
| Two-BIGINT exact tuple hit or unproved absence | O(log_F N) index pages at fanout F plus value and directory checks for N rows; absence can require O(N) reached rows | One checked index and row path for a hit; ordinary bounded checked catalog traversal for absence. |
| Counted directory live rank, verified owner | Reached branch and leaf validation plus prefix accumulation | A bounded checked directory path and constant rank accumulators; complete cold proof remains a separate cost. |
| Monotone unary BIGINT catalog census, R live rows, I index pages | Complete row checks and ordinary logical lookup; native index closure reads O(I) pages | At most 33 checked path images. A coverage decline can require the ordinary final full index walk. |
| Complete table rewrite of R rows and C columns | At least Ω(RC + L) for full row data including L variable bytes | Bounded streaming owner, active row, private spool and key proof. An inversion can require sorted runs and merges. |
| Copy-on-write point path | Reached tree and page checks plus O(FB) frame preparation and transfer for F changed path/record images | Bounded path and row scratch, immutable old page references, complete successor frames. |
| Commit or admitted full redo | O(FB) byte work | Logical redo extent 160 + 16,408F, bounded ordinary or compact resident framing, large staging windows and prepared image owner. |
| Optional deferred home prefix | O(FB) byte work per fresh record and ordered checkpoint anchors, for B page bytes and F fresh frames | At most eight records and one MiB of logical and padded prefix; one WAL synchronization per admitted append, synchronous home transfer and explicit or admission-triggered checkpoint. |
| Mixed incremental column groups | O(RC) reached typed domain and locator validation, plus O(D × 1792 × C) dirty encoding for R rows, C columns and D dirty groups | One-group scratch and up to 8D × 1792 × (C+2) scratch-file bytes with typed validity; unchanged group and directory references remain owned by their epochs. |
| Explicit reclamation census | O(R + ceil(A/64) + C_r log(1 + C_r)) census work for R reached references, A initialized band addresses and C_r credits | Bounded census scratch and graph read budget. Typed graph traversal, checks and WAL are additional. |
| Reused unchanged-table census, U distinct addresses and C credit exclusions | O(U + C log(1 + U)) set union and exclusions, with the original logical read count | Four bounded owner-local subgraph witnesses; ordinary catalog checks and new or invalidated subgraphs remain in the census. |

The persistent graph can grow across generations as readers and allocation
constraints retain old pages. File extent, process RSS, operating-system
cache and allocated blocks on the volume represent distinct resources.
Private staging allows ordinary mutations and selected analytical operators
to process file-backed rows using bounded owner state and temporary disk
storage. The cost of a speculative batch or compression carrier that fails
admission includes its attempted prefix and subsequent fallback.

The public SQL limits admit up to 128 tables, 10,000 columns per table,
one million rows per table, 30 million stored cells and 320 MiB of
accounted logical catalog extent. TEXT can occupy up to 1 MiB per
value subject to its schema. SQL output, expressions and logical work
have independent caps. The storage profile's page-address maximum,
1 GiB WAL quota, cache and epoch slots establish further independent
admission boundaries. A table with one million rows and 30 columns
already consumes the complete shared cell budget. A wide variable
payload, index or WAL can exhaust another budget first.
See @ref database_schema and the
[capacity and performance specification](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/capacity-performance-targets.md).

## 4.10 Empirical verification and limitations {#book_storage_evidence}

The representation round-trip, disjointness and transition arguments
define testable obligations. The following native observations apply to
the operational profiles identified by their source manifests. Quantitative
comparisons apply to the measured input shapes and boundaries. The cited
reports preserve sources, tool identities, commands, environment,
exact-result and first-error oracles, paired raw observations and
independent validation.

### Correctness and recovery experiments

| Obligation | Representative native fixtures |
| --- | --- |
| Exact canonical codec, signed-offset limits, mismatched identities and malformed frames | [paged_wire_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/paged_wire_tests.cpp), [paged_storage_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/paged_storage_tests.cpp) |
| Row, directory and overflow modes, corrupt slot or extent, incorrect owner, exact byte limits | [paged_rows_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/paged_rows_tests.cpp), [paged_row_values_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/paged_row_values_tests.cpp), [paged_overflow_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/paged_overflow_tests.cpp) |
| Typed index ordering, external keys, branch routing, failed probes | [paged_primary_index_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/paged_primary_index_tests.cpp) |
| BIGINT block round trips, signed extrema, validity, packed groups and projected values | [column_block_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/column_block_tests.cpp), [paged_catalog_writer_values_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/paged_catalog_writer_values_tests.cpp) |
| Root registration, stale owners, committed rows and reopen, rebase and rollback | [paged_epoch_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/paged_epoch_tests.cpp), [v3_public_database_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/v3_public_database_tests.cpp) |
| Partial private writes, definite deferred sync failure, overlap, armed poison and replay | [concurrent_writer_fault_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/concurrent_writer_fault_tests.cpp), [paged_storage_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/paged_storage_tests.cpp) |
| Group queue saturation, disjoint/stale/overlapping keys and common armed outcomes | [concurrent_writer_fault_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/concurrent_writer_fault_tests.cpp) |
| Metadata-only COW wire, crash and repeated recovery cuts | [paged_wire_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/paged_wire_tests.cpp), [paged_storage_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/paged_storage_tests.cpp), [paged_protocol_model_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/paged_protocol_model_tests.cpp) |
| Incremental dirty-group rewrites, reused qualified pages and pinned epochs | [paged_catalog_writer_tests.cpp](https://github.com/gipidevdor/GlifiStore/blob/main/tests/paged_catalog_writer_tests.cpp) |

The `--durable-read-overlap` fault fixture in
`concurrent_writer_fault_tests.cpp` uses controlled pauses during
durable installation. It verifies successful old-root queries while
the writer is paused, fresh-tail allocation with an older retained
root, eligible predecessor reuse and terminal poison with recovery.
The explicit reclamation fixture checks that an older retained root
blocks admission, release permits certification, and a later dense
write can consume reclaimed addresses without extending the file.
The returned-error tests compare the durable byte pairs with the observed
base or target state. These deterministic experiments examine the
transition invariants directly, complementing throughput measurements.

### File geometry and checkpoint observations

The historical compact and narrow-row campaigns used an Apple ARM64 host
(Mac16,3, ten logical processors, 16 GiB RAM, macOS build 26C62).
The alternating-placement campaign used the same hardware on 26C91.
Each compares the immediate prior and candidate source at its
campaign boundary and include the external SQL reference engine.
The following example reports medians of scale profiles with one million
rows and 30 BIGINT columns. All sizes denote logical main-file extent.

| Campaign | Delta before → after (MiB) | Consolidated before → after (MiB) |
| --- | ---: | ---: |
| 21 December, compact records, witnesses, group carriers, directory and overlap | 354.984 → 193.188 | 743.922 → 323.125 |
| 22 December, narrow records, deferred empty-WAL sync and read refinements | 193.188 → 143.344 | 323.125 → 273.281 |
| 22 December, alternating anchors, retained placement and relative slots | 143.344 → 129.797 | 273.281 → 259.734 |

The narrow-row campaign delta reduction is
`(193.188 − 143.344) / 193.188 ≈ 25.8%` and the consolidated
reduction is approximately 15.4%. The observed whole-file reductions are consistent with denser record pages
and include directory, index, retained-generation and segment storage. The campaigns
combine several refinements. Isolating a codec's individual contribution
requires a controlled experiment.

In the narrow-row campaign profile, median commit-plus-checkpoint latency decreased
from 651.212 to 603.991 ms for the delta layout and from 673.973 to
611.823 ms for the consolidated layout. The corresponding paired
candidate/prior median ratios were 0.928 and 0.890.
The external SQL reference required 122.812 ms at the reported measurement
boundary, leaving a substantial gap in acknowledged durable write
latency. Peak RSS of the two product layouts changed from
14.672 to 14.453 MiB and from 15.203 to 15.031 MiB.
These values describe bounded native execution on this workload. General
capacity and memory scaling require separate shape and workload checks.

Cold reopen decreased from 6.020 to 0.349 ms (delta) and 3.892
to 0.401 ms (consolidated). The corresponding paired median ratios
were 0.061 and 0.103. These measurements include the deferred
empty-WAL sync policy. The first subsequent write performs that synchronization before arming the
WAL. Measuring the combined cost requires a distinct end-to-end
write-after-reopen experiment.

See the [21 December accepted campaign (immutable Git archive)](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-compact-overlap-2026-12-21/README.md)
and the [narrow-row accepted campaign](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/README.md).
In the alternating-placement campaign, the measured million-row commit
and checkpoint reaches 576.305 and 583.470 ms from 608.797 and 618.505 ms.
The reference measures 115.333 ms on the same host. Reopen reaches 0.381
and 0.377 ms. The [final paired report](https://github.com/gipidevdor/GlifiStore/blob/2444dcb36d17d19d6eddf77a39c21f186ceea48d/engineering/evidence/native-v3-alternating-placement-2026-12-22/results.md)
retains the independent oracles, resource telemetry and observed spread.

### Overflow reading, performance tradeoffs and rejected alternatives

The narrow-row campaign also measured 1 GiB of TEXT in 32
partitions of 32 MiB (8,192 admitted values). Including reopening, the delta scan decreased from 1.250 s to 0.451 s.
The external SQL reference took 0.450 s.
The consolidated scan changed from 3.333 to 1.368 s.
The corresponding delta peak RSS increased from 54.250 to
56.281 MiB. The consolidated load stage increased from
14.605 to 16.287 s. These paired observations include the bounded
overflow-read windows and other refinements in that candidate.
With one measured pair per layout, estimating variability and isolating
individual effects require further observations.

An experiment under ADR 0073 tested sparse positional WAL
writes that omitted already checked zero padding while preserving
canonical logical bytes. A native three-frame diagnostic reported a decrease in requested writes
from 49,384 to 12,520 bytes, with allocation of 53,248 bytes in both
cases. The integrated performance evaluation
was rejected. The recorded process-attributed writes and system CPU time increased,
while improvements to mixed writer throughput and singleton commit
latency were negligible. That accepted source retained complete-frame transfer. The
subsequent compact resident framing experiment shortens the stored stream
and reconstructs complete logical frames at recovery. This experiment
motivates the separate verification of requested byte counts, storage
allocation, process counters and durable acknowledgment latency.

See the [22 December report](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/results.md)
and [ADR 0073](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0073-v3-sparse-canonical-wal.md).

In the alternating-placement campaign, the single paired 1 GiB TEXT control
retains checked row-backed pages during logical consolidation. Consolidation
changes from 8.013 to 0.661 s, main extent from 2,570 to 1,288.5 MiB and
attributed writes from 9,755.875 to 4,885.125 MiB. The consolidated scan with
reopen and verification reaches 0.411 s against 0.422 s for reference.
The [historical campaign](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-alternating-placement-2026-12-22/README.md)
retains the separate 32 MiB control and acknowledges the single-pair limit.

The subsequent compact-redo and checked-source campaign keeps the
million-row main-file extents at 129.797 and 259.734 MiB. Compact resident
framing reduces attributed writes in the 1,000-row CRUD control from
229.516 to 156.090 MiB and from 229.992 to 156.469 MiB. Both mixed layouts
reduce attributed writes from 7.625 to 4.625 MiB. Median mixed writer
service declines and write P95 rises; the retained report distinguishes
those latency controls from reduced byte traffic. Large staged transfers
retain their fixed frame geometry. The [compact-redo paired record](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/README.md)
retains the independent reconstruction and native resource evidence.

### Dedicated COW and incremental placement observations

The 22 December dedicated optional COW campaign compares ordinary and intent modes
on the preceding and candidate native Release source, separately
from the ordinary system profile. In the 1,000,000 × 30 fixture the
non-timed I/O witness records the same main-file transfer of
186,974,208 bytes and 11,411 fresh pages with both ordinary and COW
writers. The requested WAL bytes decrease from 187,231,848 to 160.
The synchronization order remains WAL, main, WAL in both arms. In
five paired timing observations, commit and checkpoint P50 decreases
from 656.149 to 577.346 ms, while process-attributed commit writes
decrease from 573,739,008 to 386,506,752 bytes. The external reference
P50 is 152.791 ms. Complete loading and checkpoint reaches 3.429 s
with COW, compared with ordinary 3.527 s and reference 3.463 s.
The [COW measurements](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/group-cow-results.md)
and [exact I/O witness](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-group-cow-2026-12-22/cow-protocol-witness.json)
preserve the distinction between requested bytes, process writes and
latency.

At one million rows and eight BIGINT columns, incremental consolidation
with one dirty group retains all 557 clean groups. Added main pages
decrease from 4,280 to 18, attributed writes from 281,620,480 to
585,728 bytes and consolidation time from 304.425 to 111.902 ms.
With four dirty groups, the candidate adds 33 pages and takes 112.658 ms
against the predecessor's 299.862 ms. Peak RSS remains around 17.4 MiB.
The retained validation scan accounts for continued work on full extent
even with few changed pages. The [incremental campaign](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/incremental-results.md)
includes clean/small controls, independent verification of group
identities and all reopened cells, and the limitations of sparse
updates across mixed-prefix placement.

### Earlier checked-census, rank and reuse observations

The 23 December [qualification record](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/README.md)
contains 715 accepted timings across the ordinary system matrix and the
four dedicated cold-writer, reclamation, packed JOIN and counted-rank
campaigns. The paired predecessor is
`4cf2405963b5f9bee1638f368d498d20704279dd`. The measured candidate source
manifest SHA-256 is
`e09013a0a47f134c63c341ff4b1ebe2ed74ae6a97ca7031f5c4db53e9e0fe2a8`.
All ordinary system profiles preserve their prior logical inputs and
durability boundaries. The previous group's 930 accepted timings and six
separate COW protocol witnesses retain their original source identities in
the distinct [22 December group/COW record](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/README.md).
The older [durable-prefix record](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/README.md)
is archived at its immutable revision.

The [cold census witness](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/cold-census-read-witness.log)
checks 2,048 sorted keys over four index pages. Its ordinary path requests
4,100 physical index reads, and its admitted checked census requests four.
The first SQL preparation requests six. Reverse encounter order requests
eight index reads during the census and retains the final complete index
walk. The same logical read quota and reached row/key checks remain
authoritative. The 100k eight-writer group+COW preparation first-round
median decreases from 818.365 to 20.378 ms. The matched complete operation
rate increases from 69.91 to 544.31 operations/s, compared with 249.77 for
the reference. Every arm retains its durable publication and final
checkpoint contract. The cold path still accounts for every reached row
and index slot. General incrementally maintained persistent catalog extent
authentication remains open.

The [counted-rank comparison](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/rank-results.md)
checks variable-work UPDATE on warm owners with five pre-established
tombstones and three nonnullable BIGINT columns. Each observation contains
four point and four short-range operations. Each operation begins a
transaction and completes a durable commit and explicit checkpoint. The
reopened relation is independently checked in bounded key windows. The
following medians distinguish preparation per operation from the total
time of the four operations of that shape.

| Input rows and shape | Preparation before → after (ms) | Four-operation total before → after (ms) | External reference total (ms) |
| --- | ---: | ---: | ---: |
| 100k, point | 45.680 → 0.091 | 235.313 → 46.018 | 47.963 |
| 100k, range | 64.034 → 0.174 | 450.763 → 47.870 | 48.010 |
| 1M, point | 460.006 → 0.101 | 1,947.637 → 44.995 | 46.790 |
| 1M, range | 636.942 → 0.220 | 3,986.541 → 45.922 | 48.013 |

For the million-row range shape, the attributed written bytes decrease
from 1,172,996,096 to 737,280, compared with 114,688 reference bytes.
The candidate peak RSS is 14.438 MiB compared with 9.359 MiB for the
reference, including seed and timed phases. These observations concern the
admitted rank proof and mutation profile; other file modes, the cold
proof and general predicate validation retain their own costs.

The [incremental reclamation comparison](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/reclamation-results.md)
compares identical durable input images. At 999,999 rows with 30 columns,
the first census median changes from 398.238 to 392.235 ms. After a
disjoint auxiliary-table mutation the second census changes from 392.098
to 13.655 ms, with 73 reclaimed pages in each case. Its separate native
I/O witness reduces requested reads from 64 to 16 after a disjoint
publication, and a mutation within the main table requires a new 70-read
census. The physical-device qualification and persistent retirement ledger
retain separate obligations. For full relational results and the
bounded native intermediate measurements, see @ref book_verification
and @ref performance_results.

### Earlier deferred home, independent publication and mixed placement evidence

The later 23 December [qualification record](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/README.md)
contains 606 accepted observations, comprising the 355 system observations
and 251 dedicated writer, mixed-coordinate and physical pair-index timings.
The [full report](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/results.md)
binds the predecessor `44b885394fc28fb303d2b00d9f654b9938e2e2eb` and
the measured candidate manifest
`86ff91fc93eede87fb14e508849500ccdbb99b86996bfc824f88c236402b5d9f`.

| Dedicated durability scenario, 100k rows/table | Prior group+COW complete UPDATE/s | Candidate group+COW | Optional group-deferred | External reference |
| --- | ---: | ---: | ---: | ---: |
| 8 writers, steady | 76.49 | 328.06 | 377.98 | 248.72 |
| 8 writers, membership changed between preparation and commit | 65.95 | 170.86 | 240.38 | 204.08 |
| 1 writer, steady | 75.82 | 77.45 | 139.74 | 236.97 |

The two-table fixture measures 32 exact UPDATEs, including independent
membership changes in its stale case, and explicit final checkpoint.
The eight-writer steady deferred-mode acknowledgement rate reaches 410.87
UPDATE/s. The final checkpoint takes 6.790 ms with 144 KiB of redo pending.
Peak process RSS is 15.00 MiB against 9.97 MiB for the reference. The
stale candidate observes zero UPDATE conflicts across all trials; the
preceding grouped mode observes 32. Four physical UPDATE generations
cover its 32 exact updates. The independent structural publications are
accounted separately. The [complete writer report](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/multi-table-results.md)
preserves its distinct acknowledgement, final checkpoint and reference
preparation boundaries.

The eight-column [mixed placement report](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/mixed-results.md)
measures the second explicit consolidation after an append of 32 rows.
At one million rows the incremental operation retains all 558 clean groups
and every original row version. Added pages fall from 4,838 to 11,
process-attributed writes from 302.516 to 0.238 MiB and latency from
1,350.034 to 247.518 ms. Peak RSS changes from 14.672 to 17.031 MiB.
A geometry-changing 7,199-row control takes the full placement route and
adds 43 pages in either revision. Mixed mutation before the timed
operation remains separate.

The [physical pair-index campaign](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/pair-results.md)
records the cost of the new durable tree. At 100k the complete tuple hit
takes 27.417 µs, compared with 37.069 ms previously and 7.000 µs in the
reference. An absent tuple takes 12.608 ms against 0.0056 ms. Loading the
index increases file extent from 5.797 to 8.500 MiB versus 2.875 MiB for
the reference; key-changing UPDATE preparation increases from 83.816
to 112.527 ms against 0.0203 ms. The current ordinary mixed writer profile
and million-row commit and checkpoint remain behind the reference, with
577.641 and 594.486 ms in the two layouts against 114.163 ms for the
latter. Optional deferred admission, persistent retirement and general
mixed/tuple incremental mutation retain separate development and
qualification obligations.

### Assurance boundary

The deferred-home campaign records 129 passing final Release and 129 ASan/UBSan tests,
both installed consumers, 49/49 ThreadSanitizer cases, all enabled
static-analysis targets, and 10,594
bounded fuzz executions without error artifacts. Its finite deferred checkpoint
abstraction enumerates 181 states and 457 transitions. Both supplemental
instrumented eight-writer group-deferred witnesses resolve all four UPDATE
generations and the exact reopened cells with zero conflicts or race diagnostics.
Instrumented coverage passes 129/129 tests across 49 separate executable
scopes with 146 correctly attributed profiles.
The preceding checked-rank record retains
its 126 final Release and ASan/UBSan passes, 46 ThreadSanitizer inventory
cases, static analysis, coverage and bounded fuzzing results. The integrated
verification records are linked in @ref book_verification.
The protected native
performance gate is inconclusive because it requires macOS build
26B131 and the recorded host ran build 26C91.

The observed source manifests and paired data establish the
recorded local campaign evidence. Exhaustive fault schedules, power-loss
behavior, system-wide lock-free progress and hardware retention have
separate verification and qualification obligations in the assurance
documentation.

Continue to @ref book_verification for the assurance method,
reproducibility and interpretation of empirical results, and
@ref performance for the maintained performance overview.

## Bounded predicate and fixed-key index refinement

The bounded primary UPDATE proof enumerates both hits and absences, preserving
original row identity and version and the entire successful statement work
allowance. Independent groups validate disjoint observed table/key coordinates
before publication. The two-BIGINT fixed-key mutation planner shares path-copy
construction with unary BIGINT and admits single selected pair erasure after
ordinary selection and predecessor validation. The repeated absence proof only
reuses an interval after full authoritative traversal under the exact immutable
source owner. The new installed-record retirement profile requires the complete
home barrier before acknowledging and settles the pending sidecar obligation
before another arm.

[Bounded predicate campaign](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/README.md).

## Consuming publication and bounded structural rebasing

The private staged publication can transfer exclusive ownership of the
staged images. Ordinary redo releases that owner once all required WAL
bytes have been transferred. Metadata-only COW releases it after checked
home transfer and digest verification. Synchronization and anchor ordering
remain part of the existing recovery protocol. Native SQL may choose COW
automatically for at least 4,096 complete logical frames on a fresh tail,
subject to the predecessor, placement and resource checks. The ordinary
logical WAL budget applies to the complete staged image set even when only
the 160-byte intent is persisted.

For bounded unary primary erasure, an original row identity is retained
through the transaction even after a private DELETE. The base cardinality
limit for a statement after D private erasures is the minimum of the
maximum row limit and its successful private input bound plus D. Rebase
validates the original hits and absences, including row versions, and
subtracts exact live row, cell and byte counts from the current extent.
Independent structural histories may share a publication on one table.
Across all admitted mutations the immutable predecessor snapshots retain
their earlier row identities and physical owners.

An owner-bound compound-key witness established by canonical construction
or independent checkpoint verification can avoid a repeated pair census.
Changing one selected pair key copies the row and index paths, using the
ordinary uniqueness transformation and a bounded pair of key edits. A
lazy reopened tree without a complete construction witness requires its
ordinary checked absence confirmation. General typed sparse compound
histories remain a separate refinement.

The [preceding native measurements](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/README.md) retain the bulk, single-table structural and compound publication boundaries. At one million rows by thirty columns the bulk control measures 693.712 to 555.306 ms durable latency, a paired ratio of 0.798. The 100k compound mutation extent falls from 17.063 to 8.750 MiB. Disjoint groups of eight mixed structural writers reach 451.02 steady mutations/s with checkpoint against 235.36 for the external reference. All these claims are confined to the admitted measured shapes.


## Automatic small redo and checked sparse compound preparation

The default public storage owner admits the verified small fresh-home and
installed-redo prefixes. A sparse mutation can choose its reserved fresh
RootSet after the actual emitted path length is known. Each compatible prefix
retains its eight-record and one-MiB limits, full logical frame accounting,
ordered acknowledgement barriers and earlier epoch ownership. Ineligible
plans retain their original admission and publication strategy.

With a complete predecessor capability, a single exact BIGINT-pair mutation
uses at most two bounded index and row paths. One original RowId and successor
row remain in private staging. A subsequent general operation reconstructs its
ordinary successor when needed. Freshly reopened and unproved owners retain
their independent complete verification and table dependency obligations.

At one million rows, retained-checkpoint UPDATE preparation falls from
695.740 ms to 107.083 µs and DELETE from 705.544 ms to 107.250 µs. Cold first
UPDATE preparation remains 478.467 ms. The 24-write 100k consolidated control
reduces total time from 421.000 to 301.104 ms, with a higher acknowledgement
P99 of 58.462 ms versus 48.770 ms previously and approximately 0.36 MiB
additional main extent. [Preceding native measurements](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/README.md).

## Adaptive group admission, checked census and dense reachability

An automatic group preference now admits overlapping prospective bounded
file-backed mutation owners to the existing independent group planner.
A transaction owns at most one registration in a fixed sixteen-participant
counter. At commit, at least two observed registrations can select the
ordinary checked group queue, with at most eight waiting and eight captured
requests. The observed count selects the strategy. Publication still requires
the existing exact dependency, page ownership, key absence and durability
checks. Collection is bounded by the existing 200 µs interval, and explicit
group mode and an individual opt-out remain available.

The checked catalog census can reuse the next entry of a verified immutable
primary leaf after ordinary descent. The actual row key and RowId must match
that immediate entry under the inherited path fences and exact owner. The
same logical path work is charged before accepting the shortcut. A decline
returns to the ordinary checked lookup. In the admitted nonnullable inline
BIGINT pair profile, checking the complete typed record carrier and reading
its two key coordinates avoids allocating every row value. Monotone key
evidence still accounts for every authoritative row and exact index member;
an unsupported carrier uses the ordinary checked decoder. A freshly opened
owner independently validates the required row and index contents.

Dense row-page reachability can likewise retain a checked owner-bound
relation between complete record slots, consecutive RowIds and row versions.
Each directory locator still requires its ordinary logical checks. A successful
retained-page replay contributes all nested graph visits to a containing
table witness. Four schema-bound table sets hold at most 8,192 row-page
proofs. Physical address reuse invalidates affected proofs before adopting the
successor owner. Poison, close and reopen end the resident proof lifetime;
independent recovery retains the ordinary graph walk. This reduces repeated
maintenance traversal while preserving exact reclaimed addresses and
checkpoint bytes.

The [native qualification](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/README.md)
and [complete 887-observation report](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/results.md)
retain 524 dedicated observations, 355 ordinary system observations and
eight further 1-GiB diagnostic observations. At 100k rows and eight writers,
steady mutation throughput including final checkpoint rises from 151.6 to
603.5/s against 235.5/s for the external reference. All eligible automatic
eight-writer waves publish four main mutation generations for 32 mutations
without conflicts. The single-writer stale 100k P99 increases by 18.6% against
the previous ordinary default. At one million rows, cold first compound
UPDATE preparation falls from 475.179 to 72.782 ms, and the rolled-back
checkpoint admission control from 474.388 to 70.922 ms. The cold missing-pair
query continues its authoritative traversal at approximately 57.5 ms.

At 999,999 rows by thirty BIGINT columns, cold reclaim including checkpoint
falls from 399.392 to 101.761 ms and changed-table reclaim from 375.237 to
44.783 ms. Each matched pair selects the same 255, 2 and 72 credits across
the cold, changed-table and disjoint phases, with identical final main-file
bytes. Peak RSS grows by approximately 1.4 MiB at that extent; the repeated
128-row diagnostic records a median paired cold ratio of 1.124 and unchanged
attributed writes. A durable retirement ledger, arbitrary group histories
and physical power-loss qualification remain open.

The ordinary million-row by thirty-column profile measures candidate
commit plus checkpoint at 543.141/526.581 ms for the delta/consolidated
layouts, against 114.117 ms in the external reference. Main-file extent
remains 129.812/240.516 MiB against 89.723 MiB. Candidate process peak RSS
measures 15.172/15.750 MiB versus 11.844 MiB, and reopen 0.325/0.380 ms
versus 1.017 ms. The candidate ordinary mixed service completes
195.84/183.55 writes/s with final checkpoint against 251.92/s in the
reference. Its workload includes seven readers and one writer, whereas the
dedicated group profile coordinates simultaneous bounded mutations. The
ordinary consolidated partitioned 1-GiB load increases from 5.369 to 7.949 s.
Four alternating diagnostic pairs give a paired median ratio of 0.9949
(range 0.6378–1.0064) with identical median attributed writes. The ordinary
result and its control population remain separate in the complete report.

@ref book_sql "← Chapter 3" · @ref book_contents "Book contents" · @ref book_verification "Chapter 5 →"
