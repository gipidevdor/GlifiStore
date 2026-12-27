# Compact V3 row-page slots with relative RowIds

This refinement of [row pages](v3-row-pages.md), [row directory packing](v3-row-directory-packing.md)
and [typed record values](v3-row-values.md) uses the immutable page birth
as the complete logical version for records published by the bounded
packed table writer. For a page with N records, all RowIds must be
positive, strictly increasing and in the interval from the first RowId
through that identity plus UINT16_MAX. Admission checks each relative
coordinate without overflowing the absolute RowId domain. Record values
and logical byte charges remain those of the selected record codec.

The `GVR3` header retains count, table ID and schema version. Its mode
at byte 6 is the little-endian value one. An eight-byte first RowId
follows the ordinary 24-byte prefix. The N slots at offset 32 consist
of a little-endian `u16` RowId difference, `u16` record offset and `u16`
length. The first difference is zero. Every record starts at the end of
the preceding record, following the complete slot extent, and has
positive length. Its version is the checked envelope birth. Mode zero
retains its original 20-byte slots and explicit version. The existing
slot limit and per-record maximum keep directory record coordinates and
all inline record codecs compatible.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Empty bounded record page scratch | Start with relative slot geometry and bind the first reached RowId through the ordinary source writer. | Private page staging. |
| Relative page, next ordered RowId fits the relative span and extent/slot allowance | Charge six bytes and the actual prepared record extent, then stage its original row and version owner. | Complete private record prefix. |
| Relative page, next RowId exceeds the span | Compute the ordinary slot extent from the existing payload and count. Convert the private geometry if the whole next record fits the ordinary page. Otherwise flush the relative prefix before admitting the next record into an empty page. | Preserve source order and every earlier transfer or resource failure. Both geometries retain the full RowId domain. |
| Page capacity reached | Flush the already prepared prefix using its admitted role and append through the existing checked page writer. | Exact qualified references and slot counts or the existing transfer rejection. |
| Checked row page opened with mode one | Validate complete prefix, first RowId, slot bound and exact contiguous extent. Check every difference, reconstructed positive ordered identity, and every record coordinate. | Immutable checked row view. Absolute identity, page birth and record span are available in constant time per slot. |
| Mode zero or malformed input | Apply the established ordinary role checks for mode zero and reject malformed reached modes, extents and coordinates through the existing row-page diagnostics. | Ordinary old-page result or corruption before lending a record. |

For N records, total record bytes R and page extent B, staging costs
O(N+R) and one bounded record page plus its already required owner
metadata. Geometry conversion costs O(1) checked arithmetic, without
copying the payload. Every admitted relative record saves 14 slot bytes,
with eight extra header bytes per page. When an out-of-span row cannot
fit the ordinary geometry, the original ordinary packer also lacks
capacity for the entire prefix and that row. In fragmented sparse input
the writer retains the ordinary capacity and order. The upper bound on
N remains the existing slot domain. The worst-case failed relative
attempt and fallback remain O(N+R). Preflight uses the relative physical
lower bound where applicable and the actual encoded extent controls the
frame budget. Encoding and validation cost O(B+N+R), with constant-time
checked slot access and unchanged page read and logical byte accounting.

## Native coordinate validation

After the owner and mode checks, the relative coordinate predicate admits
a nonempty complete slot span within the existing slot and page bounds.
It requires a positive first RowId, initial payload extent equal to 32
plus the slot byte count and first difference equal to zero. Each reached
slot then requires a strictly greater difference than its predecessor,
except for the initial zero, a difference at most the smaller of
UINT16_MAX and UINT64_MAX minus the first RowId, an offset equal to the
preceding payload end, and a positive length within the inline and
remaining page extent. Success lends only the final checked extent. The
caller still checks the envelope birth and distinguishes malformed
coordinates from a valid slot prefix followed by trailing bytes.

The scalar reference reads each complete little-endian slot. On admitted
native little-endian Apple ARM64 with NEON, after the scalar initial slot
each complete 48-byte group supplies eight slots via three byte-vector
loads. Three byte table lookups recover the difference, offset and length
lanes without aligned word loads or reinterpretation of persisted objects.
Vector predecessor lanes incorporate the last reached scalar or vector
slot. Length and offset bounds are checked before adding the lanes, so the
resulting ends fit unsigned 16-bit lanes without wrapping. Bounds and
adjacency must hold in every lane before committing the new checked
prefix; the exact remaining tail uses the scalar predicate. Rejection at
any coordinate has the same corruption diagnostic and exposes no extent
or borrowed record, even when multiple lanes fail. No group reads beyond
the supplied slot span. Both strategies have O(N) time, O(1) auxiliary
space, no additional I/O or retained owner, and do not allocate. The
native strategy requires exact scalar/native admission and extent tests,
unaligned and malformed lane/tail controls, plus paired native measurements
before use by default.

Verify independent wire bytes, sparse relative keys, maximum difference
and maximum absolute RowId, wrong birth, unordered/overflowing differences,
malformed reserved mode, short bodies and overlap/trailing bytes. Exercise
old and new role coexistence, ordinary fallback at an out-of-span RowId,
record packing boundaries, overflow ownership, directory leaves, retained
snapshots and mutation/reclamation. Native Release measurements compare
file extent, write traffic, commit and read latency, RSS and small or
fragmented controls against the immediate prior source.
