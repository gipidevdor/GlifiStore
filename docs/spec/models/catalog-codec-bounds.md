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
The [default V2 capacity model](default-v2-capacity.md) governs current row,
cell and image bounds.

`Q={admit,schema,base_guard,base,delta_guard,delta,finish,accepted,rejected}`.
`Q0={admit}` with a live, stable catalog or byte span and a private, empty result.
`Modes={encode,decode}`. `D` extends FE-CODEC with the minimum encoded row width
for the validated schema and the bytes required after the base segment. `Sigma`
includes schema validation, checked byte transfers, segment admission and result
return. `Out` is an owning result or a checked error. Count-only validation and
indexed encoding use the same allocation-failure transition.

| Transition | Guard, effect and outcome |
| --- | --- |
| Encode text field | Require a text length up to 1 MiB and sufficient space in the 320 MiB output budget. Write the existing four-byte count followed by exactly that many character bytes. Zero length emits the count and no character bytes. |
| Decode text field | Check the four-byte count against the text limit, optional nonempty name guard and remaining span. Consume exactly that count and construct owning text from those bytes. Zero length produces empty text. |
| Validate schema | Check column names for uniqueness using views borrowed from the stable column vector while this check runs. Validate type indices before calculating row widths. Destroy the temporary views before the schema is moved or mutated. |
| Decode `schema -> base_guard -> base` | Check the row/cell limits. Before allocating a nonempty base, verify that the remaining bytes can contain its cells and the mandatory eight-byte delta-row count. Reject an insufficient span as `corruption`. For an empty base, the subsequent count read checks its own extent. |
| Decode `base -> delta_guard -> delta` | Check the row/cell limits and verify that the remaining bytes can contain the delta cells. Reject an insufficient span as `corruption` before reserving row storage. |
| Decode `base` or `delta` | Continue field availability, tag, type, schema and key checks for every value. Sufficient lower-bound bytes permit allocation and parsing without authenticating any field. |
| Either mode on checked failure | Discard the private output or candidate. Move the diagnostic into the result without copying its text. |
| Either mode on allocation failure | Discard private state and return `limit` with an empty diagnostic when `std::bad_alloc` prevents preparation or diagnostic construction. Return the error without a further allocation. |
| Indexed encode success | Install the staged offset and key witnesses after the complete checked payload is available. These assignments allocate no memory. |

The allocation-failure transition adds constant work and auxiliary space for
the result itself. Unwinding drops only the owners created by that attempt,
bounded by the existing preparation and candidate-size limits. A rejected
indexed encode or memory validation leaves the previous witnesses intact.
Row-record encode, row-record decode and append measurement share the same
resource-error rule and retain their existing admission and validation order.

The catalog allocation witness in [catalog tests](../../../tests/catalog_tests.cpp)
sweeps ordinary allocating operations on a small validated catalog, and checks
that allocation remains unavailable while forming each error. The indexed witness
crosses a rejected direct extent and a successful growing encode, and compares
canonical bytes and staged key metadata across the cuts.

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

After delta extent admission, an all-BIGINT, non-nullable schema
constructs a native integer delta. Each cell begins with the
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

## Dense BIGINT catalog base columns

Status [I] implemented after prior review. A consolidated base may own
BIGINT NOT NULL cells as signed 64-bit words, including its primary key.
Other columns use ordinary cell vectors. An already owning ordinary base
with no dense directory, or a mixed base with an ordinary key column, is
also admitted.
The [column bound model](column-statistics-pruning.md) continues to govern
the derived extrema, modular sum and NULL metadata.

| State and event | Guard, transition and outcome |
| --- | --- |
| `base_guard`, prepare | After the existing schema, count and minimum wire extent checks pass, prepare the private base directories. Choose the dense slot for BIGINT NOT NULL. Check primary keys from stable signed cells in arrival order. |
| `base`, decode dense column | Reserve only its admitted row count. At each visit decode the existing BIGINT tag and little-endian word into the dense slot, admit the key when applicable, then update the same statistics. A non-BIGINT tag takes the ordinary reader to preserve malformed, truncated and schema diagnostics at that visit. |
| Encode or count a dense base | Require the dense directory to match the schema extent. At each column visit require a dense slot of exactly the base row count with an empty ordinary slot for the admitted kind, or an empty dense slot for an ordinary column. Validate a dense key from its stable signed slots. If its whole extent does not fit, check each key and its bytes in turn to preserve the first rejection. Count-only ordinary dense columns need no integer reads. |
| Any active state, reject | Discard private directories and any temporary output. Retain the existing checked failure and allocation-error outcomes. Key checks visit admitted slots in their prior order. |
| `finish`, accept | Return the existing owning catalog after all tables and trailing bytes are checked. The byte span stays borrowed through the operation and no view of it is retained. |

For `R` admitted base rows, `C` columns and `K` dense columns, the dense
payload holds `R*K` signed words in place of that many variants. Directory
entries cost `O(C)` space and every dense column uses its row count as
the allocation request. The decoder reads each admitted cell once in
canonical order with constant dense-cell scratch and no extra I/O. It
adds no retries. Encoding visits each dense word. Counting needs constant
work per dense non-key column after schema and shape checks. A dense key
adds its existing membership checks with no boxed copy. Key replay, bytes,
errors and memory bounds retain their existing contracts. No storage format
or publication transition changes.

The [catalog witness](../../../tests/catalog_tests.cpp) verifies ordinary-to-dense
decoding for a mixed base with signed extrema, derived bounds and a disordered
primary sequence. It re-encodes and counts the same canonical payload, rejects
invalid dense shapes on encoding and checks the first of competing malformed
tags and duplicate keys on decoding. Native Release reopen and peak RSS
observations use the previous ordinary representation as the reference.

## Native BIGINT block reopen

An admitted native delta of at least 64 rows can fill one private
block tail at a time. Its schema has only non-nullable BIGINT
columns. Each iteration borrows the occupied tail of the block prepared
for the next row, clipped by the remaining logical row count. The
decoder's catalog owner is private throughout this operation.

At the start of a block, divide the remaining byte extent by the native
cell width to check that the destination cell count fits. Within that
bounded span, check each tag in row and column order and decode its
payload with the existing explicit little-endian representation. The
reader advances by the extent of the valid prefix. An unexpected tag
stops that prefix before the mismatched cell. An insufficient byte
extent admits an empty prefix. The decoder admits every key in the valid
prefix in encounter order before processing a later mismatched cell.
The ordinary native cell reader resumes at the same cursor and column
with its exact malformed-value, truncation or schema diagnostic.

The prepared tail contains at least one complete row and has the same
bounded block capacity as ordinary append. The prior row and cell
admission bounds every block and product. Every source access follows
the division guard, and the block path stops at the first unadmitted
tag before reading its payload. The variant and short native routes
retain their usual traversal. Rejected private rows and block owners
are discarded without publication. A successful decode yields the same
logical rows and re-encodes to the same canonical bytes.

Compare Release reopen for narrow and wide native deltas, with a tiny
native fixture and a nullable fixture as controls. Check the first
malformed cell after a valid prefix crossing a block boundary, with a
later invalid cell present. Resource and storage recovery contracts
remain in FE-CODEC.

## Value delta block reopen

An admitted Value delta with at least 64 rows can fill the occupied tail
of one block at a time. Block geometry determines the number of complete
rows in the prepared tail. A wide row can occupy its own block. The
prepared cells belong to the private candidate, remain live across later
block appends, and contain no committed rows before their individual
decodes. Short deltas keep the ordinary one-row preparation.

Each row within the tail applies the existing row-major cell transitions.
A schema of non-nullable BIGINT columns can take the direct BIGINT
transition when its Value representation is required for key ownership.
The direct BIGINT route and the fixed-point layout check share the same
schema predicate. A fixed-point layout also requires its existing storage
mode, key ordering and segment guards.
A complete BIGINT tag and eight-byte extent admit every bit pattern of
the payload. Any other input follows the existing value and schema checks
from the same cursor. Other Value schemas follow the ordinary typed
reader for every cell.

When a decoded cell is a primary key, validate its membership before
reading the next cell, including within the same row. The key prefix
contains exactly the previously admitted keys in physical order. On
inversion the existing membership replay visits that prefix, including
any earlier base rows. It never consults reserved tail cells. These
invariants preserve key references, duplicate detection, and the first
applicable malformed-value, truncation and schema diagnostics. A failed
allocation or check rejects the candidate without publication.

Check exact row order and bytes for nullable and keyed deltas, including
a partial final block. A malformed cell following an earlier duplicate
must yield the duplicate diagnostic. A malformed cell before a later
duplicate must yield its own diagnostic. Compare Release timings with
short and unrelated native delta controls.

## Packed BIGINT block reopen

The [packed keyed delta refinement](catalog-ordered-bigint-keys.md#packed-keyed-delta-cells)
admits any all-nonnullable BIGINT width and validates primary keys from its
native slots. For a block, inspect up to the available canonical BIGINT
extent, then consume the admitted keys in encounter order before processing
the first differing tag through the ordinary reader. An admitted key or
type failure still discards the private catalog. This replaces the earlier
specialization that decoded ordered BIGINT pairs into boxed `Value` cells.
[Historical native OLTP results](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-oltp-reads-local-2026-12-02/README.md)

## Private aligned decoder append

Status [I] implemented after prior review.

The existing block routes for native BIGINT and Value cells exclusively
own their empty delta at admission. They reserve section references for the
checked row count before entering the block loop. The short-row route and
general delta append retain their existing editable and shared modes.

| State and event | Guard, transition and outcome |
| --- | --- |
| Reserved, prepare next block | The private decoder is at a block boundary with a positive remaining row count. The reserved directory can accommodate any new section reference. Prepare one block owner and, only at their boundaries, one group and one section owner. |
| Prepared, attach | Attach all prepared owners along the private editable path, then admit exactly the lesser of the remaining rows and block capacity. The returned initialized span contains only the admitted rows. |
| Attached, decode cells | Use the current block decoder, including any ordinary cell fallback. Every earlier cell address remains stable. |
| Any active state, reject | Discard the private table. Preserve the current checked byte, schema and key diagnostics and the enclosing allocation failure contract. |

Section capacity and ownership are established by the private decoder before
block preparation. No allocation can occur during attachment. The logical block
boundaries, short last block, buffer initialization, row addresses and post-open
copy-on-write path are unchanged. The prepared owners are held in a fixed number
of local slots, eliminating the temporary vector allocation for each one-block
append. For admitted row count `N`, width `W` and block capacity `R`, allocation
and attachment cost is `O(ceil(N/R))` excluding cell initialization. Cell
initialization, decode and retained storage remain `O(N*W)` on fixed-width
inputs. Text transfers and disordered-key fallback retain their existing bounds.

Verify a partial tail across a directory section boundary, checked failures at
that boundary, re-encoded bytes, and later appends to both private and shared
opened copies. Compare native Release decode against the prior source for large
native and keyed inputs, with a small control. File reopen measurements include
the unchanged snapshot and catalog admission phases.
