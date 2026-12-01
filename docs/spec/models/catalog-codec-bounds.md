# Catalog codec byte transfer and allocation bounds

- Status: implemented refinement of [FE-CODEC](frontend-tooling.md#fe-codec-catalog-payload-encoding-and-decoding-i)
- Requirements: GFS-FOUNDATION-001, GFS-STORAGE-001, GFS-MODEL-001
- Authority: [`encode_catalog` and `decode_catalog`](../../../src/catalog/catalog_codec.cpp)

The refinement uses `M=(Q,D,Sigma,->,Q0,Inv,Out)` from the
[operational-model contract](../operational-model-v1.md). It preserves the
`GSCAT001` format and result error classes. The subsequent
[wide-column refinement](wide-column-capacity.md) broadens admitted schemas
without changing field representation; old readers reject the newly admitted
wide-schema subset as described in [ADR 0011](../../adr/0011-wide-column-capacity.md).

`Q={admit,schema,base_guard,base,delta_guard,delta,finish,accepted,rejected}`.
`Q0={admit}` with a live, stable catalog or byte span and a private, empty result.
`Modes={encode,decode}`. `D` extends FE-CODEC with the minimum encoded row width
for the validated schema and the bytes required after the base segment. `Sigma`
includes schema validation, checked byte transfers, segment admission and result
return. `Out` is an owning result, an existing checked error class, or an
uncovered allocation exception as described by FE-CODEC.

| Transition | Guard, effect and outcome |
| --- | --- |
| Encode text field | Require a text length up to 1 MiB and sufficient space in the 64 MiB output budget. Write the existing four-byte count followed by exactly that many character bytes. Zero length emits the count and no character bytes. |
| Decode text field | Check the four-byte count against the text limit, optional nonempty name guard and remaining span. Consume exactly that count and construct owning text from those bytes. Zero length produces empty text. |
| Validate schema | Check column names for uniqueness using views borrowed from the stable column vector while this check runs. Validate type indices before calculating row widths. Destroy the temporary views before the schema is moved or mutated. |
| Decode `schema -> base_guard -> base` | Check the row/cell limits. Before allocating a nonempty base, verify that the remaining bytes can contain its cells and the mandatory eight-byte delta-row count. Reject an insufficient span as `corruption`. For an empty base, the subsequent count read checks its own extent. |
| Decode `base -> delta_guard -> delta` | Check the row/cell limits and verify that the remaining bytes can contain the delta cells. Reject an insufficient span as `corruption` before reserving row storage. |
| Decode `base` or `delta` | Continue field availability, tag, type, schema and key checks for every value. Sufficient lower-bound bytes permit allocation and parsing without authenticating any field. |
| Either mode on failure | Discard the private output or candidate. Preserve the source and the existing distinction between checked failures and escaping standard allocation failures. |

**FE-BOUND-1.** A validated schema has between one and 10,000 columns. Each nullable
column requires at least one byte per cell for its tag. For non-nullable BIGINT,
DOUBLE, TEXT, BOOLEAN, DATE, TIMESTAMP and DECIMAL, the respective minima are
nine, nine, five, two, five, nine and ten bytes. Clock times, zoned timestamps
and both interval families have a nine-byte minimum. The sum `w` is in
`[1,100000]`. [ADR 0034](../../adr/0034-sql-temporal-decimal-types.md)
[ADR 0035](../../adr/0035-sql-time-and-interval-encodings.md)
Column-major base storage and row-major
delta storage each require at least `w` bytes per row.
**FE-BOUND-2.** The base guard first checks the mandatory suffix fits and then
compares `base_rows <= (remaining-8)/w`. The delta guard compares
`delta_rows <= remaining/w`. Division avoids multiplying untrusted counts.
Before either division, an explicit `w != 0` guard rejects a zero minimum width
as `corruption`. Schema validation already implies a positive width; retaining
this local guard makes that prerequisite independently checkable and fail-closed
if future type changes violate the invariant.
Actual encoded fields continue to have individual cursor checks. The lower bound
can include bytes from a later table, so this check does not prove that the current
table is complete or establish a total allocator budget.
**FE-BOUND-3.** Text transfers copy the same character bytes in order, including
embedded NUL and high-bit bytes. The decoder returns independent owning strings.
The name-uniqueness views never outlive their referents. Integer field encoding
and the byte order for all values follow FE-CODEC.

The comparison witness is a hand-authored small `GSCAT001` payload covering
arbitrary text bytes and empty text. A mixed base/delta witness covers nullable
tag-only cells and minimum-width non-nullable fields at exact boundaries. Bounded
truncations must reject without consuming out-of-range bytes or returning a partial
catalog. `Reader::text` checks its remaining span before copying, and
`decode_catalog` applies the row-width guards before reserving segment storage.
The accepted byte-set argument follows from FE-BOUND-1 and every canonical
base segment being followed by a delta count. Standard allocator failure,
quantitative speed gains and exhaustive format equivalence remain open.

## Checked direct native BIGINT decoding

After delta extent admission, an unkeyed, all-BIGINT, non-nullable
schema constructs a native integer delta. Each cell begins with the
current cursor and a live, private destination slot. If at least nine
bytes remain and the first byte is the BIGINT tag, read the next eight
bytes in little-endian order as a signed 64-bit bit pattern. Consume
nine bytes and fill that slot without constructing a SQL Value.

A different tag or insufficient bytes retain the cursor and use the
existing typed reader and schema check. That reader retains the first
applicable malformed-value, truncation or schema diagnostic. On either
path, bytes outside the admitted cell are unread. Source and temporary
row storage remain bounded and separately owned. A rejected catalog
never exposes the cursor or a partially filled row. Every integer bit
pattern is admitted by this schema after the tag and extent checks.

Compare re-encoded bytes and all integer cells on a multi-block fixture.
Use signed endpoints and malformed tags with later failures to witness
the same check order. Full catalog row-bound checks still precede row
allocation.
