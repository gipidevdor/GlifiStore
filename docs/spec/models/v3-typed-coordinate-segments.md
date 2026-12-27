# V3 immutable typed coordinate column segments

- Accepted refinement of GFS-STORAGE-001, GFS-FINAL-PAGED-HTAP-001 and
  GFS-TX-001.
- Composition [V3 durable column segments](v3-durable-column-segments.md),
  [paged consolidation](v3-paged-consolidation.md), [fixed signed block
  codec](bigint-column-block.md), [row directory](v3-row-cursor.md),
  [schema binding](v3-file-foundation.md) and [operational
  models](../operational-model-v1.md).

This refinement uses the existing checked signed 64-bit delta block as
a physical encoding of exact scalar coordinates. The logical column
type is named by the actual immutable table schema and a redundant
explicit wire tag at each reached column group. The original modes zero,
one and two retain their exact BIGINT-only bytes, reader checks and
performance strategies. No second catalog, allocator, visibility
authority or persistence format is introduced. The [wire decision](../../adr/0085-v3-typed-coordinate-column-segments.md)
defines the new manifest mode for native recovery and equivalence
qualification.

## Type and value contract

Admit a nonempty mixed fixed-coordinate schema of at most 32 columns.
At least one column has a type other than BIGINT. A checked schema
contains the exact declared modifiers and nullability before admitting
a coordinate codec. The signed integer lane is the following complete
storage coordinate of a present value.

| SQL type | Stable schema tag | Coordinate and checked reconstruction |
| --- | ---: | --- |
| BIGINT | 1 | Original signed value. |
| BOOLEAN | 4 | 0 or 1 only. Reconstruct the BOOLEAN alternative. |
| DATE | 5 | Signed epoch days. Check narrowing to int32 and Date::valid_days, then use Date::from_days. |
| TIMESTAMP | 6 | Signed epoch microseconds. Check the original calendar range and fractional-second precision. |
| DECIMAL | 7 | Exact signed coefficient. Its scale is the checked column's declared scale. Require the exact stored scale and valid coefficient under declared precision before encoding; reconstruct with Decimal::from_parts and the existing declaration-fit test. |
| TIME, TIME WITH TIME ZONE | 8, 9 | Exact civil or normalized UTC microsecond-of-day coordinate. Use the existing range predicate and typed factory. Preserve the declared fractional-second quantum. |
| TIMESTAMP WITH TIME ZONE | 10 | Exact normalized UTC epoch microsecond coordinate and declared fractional-second quantum. |
| INTERVAL year-month, day-time | 11, 12 | Exact signed coordinate under the selected interval family. Use the existing coordinate range and column qualifier checks, including field range, leading precision and fractional quantum. |

The stored coordinate and the actual value alternative are bijective on
each admitted non-NULL column domain. DECIMAL uses the schema's actual
scale, rather than a numeric normalization. Zoned types retain their
existing normalized UTC coordinates. NULL is an absent lane in the
original canonical validity bitmap. A nonnullable column rejects any
absent lane. An absent lane lends no typed coordinate. The delta codec
writes and checks its canonical padding and absent bits independently.
No comparison of SQL NULL is inferred from a fabricated coordinate.

Other schemas, including REAL and TEXT and wider mixed schemas, retain
existing row-backed physical placement. The existing all-BIGINT profile
does not acquire this new column-count limit. Floating bits, numeric
ordering, variable-length TEXT ownership and dictionary compression need
separate reviewed contracts. In the first typed profile there is no
cross-type coordinate comparison and no raw BIGINT projection over a
non-BIGINT column.

## Wire and owner refinement

Use manifest discriminator 3, chosen only for the admitted mixed
coordinate schema. The same 64-byte GCM3 manifest binds the table
identity, schema version, segment identity, row count, column count
and exact directory reference. The manifest's former reserved word
at byte 44 remains zero. Mode three chooses the existing canonical
witness geometry by row count: one 256-row witness for a short segment
and groups of up to 768 rows in larger segments. Directory and logical
terminal coordinates remain the same dense radix geometry. The group
size remains 1,792 rows. The checked physical segment page-count upper
bound is therefore unchanged for equal input dimensions.

In every reached mode-three GCP3 group, the group word at byte 44 is
the stable little-endian u32 schema type tag from the table above.
Its high bytes are zero. Old modes still require the whole word to
be zero, and their admitted schema remains entirely BIGINT. Bind the
new tag to the actual schema column, the original owner triple,
column ordinal, first group ordinal, exact active row count, tile
count and the existing checked payload lengths. The individual tile
body remains the same canonical signed delta codec. Its schema
declarations are not derived from payload bytes. Store one stable tag
for each column group, rather than tags per cell.

Mode three can compose the existing adjacent-column GCS3 carrier
without changing its header or length table. Permit that carrier
geometry only under the established bounded 8-through-32-column,
four-full-group shape predicate. Each packed logical column follows and
checks its own original directory edge and inner type tag. Its inner
group's typed payload validation remains at that reached coordinate.
A malformed shared carrier cannot supply a valid inner owner. The new
mode's carrier eligibility is deterministic from the schema extent
and row count and does not depend on available workers. In the initial
refinement worker preparation remains the proven all-BIGINT nonnullable
profile. The mixed encoder uses the same scalar group/canonical
adjacent packing machinery. Native qualification determines whether
mixed carriers or further parallel strategies establish a benefit.

Mode three rejects an all-BIGINT schema, unsupported SQL type, unknown
mode, invalid or mismatched type tag, incompatible group owner, or
wrong active extent. Modes zero through two retain all previous
constraints including their admitted carrier and witness modes.
The exact qualified table/schema/directory references continue to
be checked on the actual retained anchor.

## Guarded transitions

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Checked table prefix eligible by exact fixed-coordinate schema and row count | Compute the same checked upper bound on witness, logical column, directory and manifest pages; admit row/cell limits and ordinary catalog allocation limits. Use the existing bounded relative placement rule, with typed canonical cell-width accounting. | Optional typed placement or ordinary row-backed placement. |
| Prepared private source | Transpose one admitted group, retaining exact increasing RowIds and all coordinates with separate validity words. Read and verify actual typed values in the ordinary source order, preserving DECIMAL scale and temporal precision. The group owner may use existing dense BIGINT column borrows when available. | One private typed group, or the original checked source failure. |
| Private group/tile coordinate | Verify each present raw coordinate against the bound schema and reject invalid nullability before invoking the existing signed delta codec. Emit the canonical group tag, exact owner and extents; compose adjacent carriers where admitted. | Exact private immutable pages and qualified directory edges. |
| Candidate segment complete | Finish the existing row-directory and descriptor transition. Every original stable RowId/version is supplied to the witness and matching directory slot. Complete accounting, key validation and WAL preparation remain the ordinary writer's authority. | One atomic successor or private rejection; old snapshots retain their earlier placement. |
| Unchecked segment under retained owner | Open the manifest and verify the actual table/schema/column count, selected mode and extent. Check every reached qualified witness and directory edge as in the original reader. | Exact typed segment source; no derived coordinate is used before checks. |
| Request row, projected cell or point | Validate exact RowId/version/segment/ordinal, the group owner/type tag and complete reached block. In mode three validate the domain of every present lane before publishing a checked tile or requested lane. Decode the requested coordinate using the actual SQL value alternative and bound modifiers. | Original SQL NULL or typed value in encounter order, or the first reached failure. |
| Full storage verification, including hidden overlays | Verify every manifest-admitted witness, directory and logical inner group, then each reached tile's complete typed-domain invariants using the shared decoder. Check malformed later lanes even when a row was overlaid in the directory. | Existing independent graph verification with complete typed coverage. |
| Layout-changing DML or unsupported fast-path shape | Use ordinary typed row materialization, key comparison and row-backed mutation or the already admitted pure BIGINT path. Retain the checked prefix only where the existing layout transition permits it. | Existing SQL diagnostics, identity, accounting, rollback, recovery and publication semantics. |

A decoder validates the complete reached typed tile even if the request
names one earlier lane. Invalid SQL domains can therefore reject at the
new typed tile boundary. Keep this explicit checked physical boundary
distinct from SQL logical work/first expression failure. Borrowed tile
cache coordinates become valid only after all type checks succeed. An
overwritten or rejected cache cannot preserve a new coordinate witness.
No SIMD or range strategy interprets a BOOLEAN, DATE, DECIMAL or
temporal coordinate as a SQL BIGINT. The integer block's word and SIMD
byte implementations remain reusable for physical coordinate decoding
through the same exact reference codec.

## Implementation seams and bounded source ownership

- The private schema wire codec already has an explicit type-tag map.
  Factor that exact map into a shared storage scalar-codec helper and
  reuse it for the group descriptor. Keep the existing schema bytes
  unchanged. Do not persist the C++ enum representation.
- Define a typed-coordinate encoder and decoder in the storage scalar
  boundary using valid_column_attribute, decimal_matches_column,
  the existing time and interval coordinate helpers, and
  matches_temporal_column_modifiers. Check the actual Value
  alternative before any scalar extraction. Decode checks narrowing
  and scalar factory return values before constructing a Value.
- src/storage/paged/column_segment.{hpp,cpp}: generalize the
  existing segment writer/reader entry points and shape with the new
  mode and checked scalar tag. Reuse the current signed block codecs,
  witness/directory geometry, group and carrier encoders. Keep the
  BIGINT-only native traversal and parallel callbacks gated on the
  complete admitted schema. The reader's row, project_row_into and
  read_point methods produce the typed alternative; the integer
  value, project_bigint and copy_dense_row entry points expressly
  require the corresponding BIGINT schema proof.
- Use one component name for the generalized segment reader and writer
  and update their internal readers and native tests together.
  src/catalog/paged_primary_read.cpp, the catalog walker and table
  cursor in paged_catalog_reader.cpp, segment-demoting DELETE in
  the catalog writer, and src/storage/paged/reachability.cpp already
  borrow the same segment reader and its row/point/full-storage
  methods. They must propagate exact typed values and retain existing
  byte budget and RowId/version checks. Existing BIGINT cursor
  projected_bigints and construction witnesses remain gated on full
  dense BIGINT schemas.
- In paged_catalog_writer.cpp, generalize bigint_prefix_rows
  into an explicit physical column-placement predicate using the
  checked coordinate schema and type-specific fixed canonical
  non-NULL cell widths for mixed inputs. Retain the existing
  all-BIGINT placement estimate byte-for-byte. The existing page-count
  upper bound is the preflight authority; packing does not relax it.
  write_paged_columns and ReplacementColumnGroup convert the
  existing checked cells into typed coordinates and validity, leaving
  the all-BIGINT direct lane borrow and strided stream paths intact.
  The latter already owns one bounded row-group transpose and the
  full private replacement remains the fallback.
- PagedWorkingCatalog::stage_consolidation must distinguish a
  fully physically placed table from a previously metadata-only
  consolidated typed table. The latter is eligible for upgrade on
  consolidation if its actual checked schema and row count admit the
  new mode. Unsupported already-consolidated row-backed tables remain
  a no-op. The opt-in prepared consolidation admits existing fixed-coordinate
  schemas for complete staging and for bounded dirty-group placement under
  its exact owner and dense RowId proof. A pending metadata-only physical
  upgrade or a shape outside that admission delegates the catalog request
  to ordinary preparation. The ordinary private table path already verifies
  typed rows and keys. Physical projection requires the segment manifest
  and its checked physical owner.
- PagedDmlTable::consolidated_bigint_segment currently denotes
  any admitted physical manifest. Generalize its name/meaning to
  physical segment presence and independently retain the explicit
  dense BIGINT guards on point/range fast paths. Typed changes whose
  proof is not generalized use ordinary paged row mutation. Keep the
  exact primary key map and descriptor authority.

For R rows, C <= 32 mixed columns and T = ceil(R / 256) tiles, the
lower bound on a complete typed construction or complete validation
is the processed R*C cells and the required physical page bytes.
A checked one-group transpose owns at most 1,792*C signed coordinates,
1,792 identities and ceil(1,792*C/64) validity words. The existing
bounded group buffers and page-image spill owner remain authoritative.
A single typed tile validation adds O(256) present-coordinate checks,
and a requested complete row owns O(C) Values while borrowing checked
per-column frames. Whole-segment encode/decode is O(R*C) cell work plus
the ordinary radix and physical byte work. Coordinate magnitude does
not change that bound. The signed block worst-case remains eight bytes
per delta plus the bounded optional validity bitmap and header, so
adversarial full-width or all-NULL input fits the same physical
page preflight. Carrier packing is linear in encoded bytes and retains
at most a current and pending adjacent group. The existing private
catalog staging and retained epoch/page limits remain independent
bounds; no second table-sized resident coordinate store is needed.

The [incremental column-group model](v3-incremental-column-groups.md)
extends the opt-in prepared path under ADR 0096. Each mixed source
stages signed coordinates and one validity word per row, retaining
the ordinary checked tile domain and exact canonical row width.
Clean group verification can reuse checked tile frames without owning
a reconstructed row. Typed coordinate scans, range/statistics operators,
parallel preparation of mixed coordinates and broader incremental
mutation or scheduling remain separate refinement obligations.

## Checked typed tile reuse and owning row admission

A complete sequential row read already validates every column tile it
reaches, including the present coordinate of every lane. The decoded
fixed-type Values can share that exact column frame's lifetime, removing a
second reconstruction when later rows consume the same tile. A typed
coordinate frame can lazily acquire one owning array of 256 Values. Only
non-BIGINT typed columns use this optional representation. The fixed
BIGINT coordinate path and point-reader scratch retain their existing
representations. Failure to acquire the optional array before validation
keeps the ordinary checked coordinate path for that frame, without a new
allocation retry on later tiles.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Requested tile differs from the frame's checked tile | Withdraw the previous tile identity and validity; optionally acquire the fixed typed value array once per frame. Read and verify the same directory/group and canonical block as before. | A private unadmitted frame, or the ordinary checked rejection. |
| Decode reached tile | Decode all present coordinates in original lane order and retain the admitted typed alternative when the optional owner exists. Absence remains represented by the checked validity mask. | The same full-tile validation and first failing coordinate; no partially validated tile can lend a lane. |
| Entire tile succeeds for its actual column and immutable group | Publish its checked `first_tile` and completed validity to the existing frame. | Repeated same-tile row reads may copy the exact retained fixed Value. A declined cache reconstructs the already checked coordinate by the ordinary decoder. |
| Complete segment row requested through the cursor | Verify the qualified row identity, visit every column in schema order and fill a private Row with reused vector capacity. Count each present fixed canonical cell width and each absent one-byte tag from that same admitted lane. | Exact owning typed row and its canonical payload extent. No omitted cell or persistent byte validation. |
| Complete row decoded | Check the ordinary per-row byte limit before shape admission, then the cumulative catalog byte bound and identity/result publication using the exact payload extent. | The same catalog byte total, row count and first limit or corruption as ordinary decoding. |
| Failure, end, or another source case | On rejection close the cursor under the usual contract and discard the private row. A row-backed record releases the prior row and uses the existing complete checked decoder. | Complete row only on success, ordinary end/failure and no surviving borrowed lane. |

For declared admissible fixed types the canonical catalog payload width is
exactly the existing tagged cell's width: BOOLEAN two bytes, DATE five,
DECIMAL ten, all other admitted non-NULL coordinates nine and NULL one.
The row vertex's schema and completed validity establish this extent before
it is charged. The complete checked row and its payload do not need a
second value traversal to count the same fixed canonical widths. The older
full measurement remains in independent graph, recovery and ordinary
point validation paths. The bound C <= 32 applies to typed columns, so
retained reconstructed values occupy at most C·256 fixed Value objects per
cursor, and each row's reusable destination owns at most C values. The
optional allocation and decode happen only for reached tiles, with no
larger-than-tile allocation, and the checked frame retains its original
signed coordinates and validity for ordinary scalar fallback. Whole-row
work remains O(C), with O(C) owned output and O(C·256) bounded frame
storage independent of row count. The additional validation work per
tile is O(256) for each reached typed column, and copied row values do
not repeat the type-specific scalar reconstruction. Fixed arrays never
cross the borrowed reader, column or snapshot owner.

Check malformed later lanes even when the first row is requested, short
and full tiles, validity changes at adjacent tiles and overlaid row records,
signed temporal/DECIMAL extrema, repeated cursor reads, rewind, exact
one-row and cumulative payload limits, empty and rejected cursor
transitions and mixed row/segment sequences. Compare native typed scalar
scans with the prior fully checked path and packed BIGINT controls. A
point read still certifies the entire reached typed tile through the ordinary
point decoder; this scan refinement does not imply a point latency claim.

## Required verification

Check old manifest modes and exact unchanged BIGINT page bytes against
the preceding source. Use independently assembled mode-three manifest,
group tag and checked payload witnesses. Reject unsupported and forged
tags, a mode-three all-BIGINT or TEXT schema, mismatched type/column
identity, malformed lengths and validity, noncanonical signed delta
bytes, invalid BOOLEAN coordinates, date narrowing and calendar
boundaries, declared temporal quanta and interval qualifiers, decimal
coefficient/precision and exact stored scale. Verify invalid later
lanes in a reached tile and hidden overlaid typed columns during
graph verification. Test short/full/fragmented groups, carrier/radix
cuts, empty segment rejection, all-NULL and sparse/dense validity,
signed extrema, deterministic scalar typed reconstruction and the
existing first reached physical failure.

Exercise normal public consolidation on mixed schemas containing
nullable BOOLEAN, BIGINT, DATE/TIMESTAMP, DECIMAL, time/zone and interval
values. Compare every typed alternative and exact DECIMAL scale,
metadata-only earlier placement upgrade, no-op repeated consolidation,
pinned older reader, direct typed primary lookup, SELECT, supported
JOIN and aggregate, insert after consolidation, UPDATE/DELETE and
layout demotion, reopen, rollback, fault cuts and reclamation. Verify exact
unchanged typed carrier addresses and row versions across an appended suffix,
nullable BIGINT-only mode, incompatible packed geometry fallback and the first
reached malformed clean tile diagnostic before any publication.
Exercise unsupported mixed TEXT/REAL row-backed placement and the
unchanged packed all-BIGINT controls. Preserve malformed and rejected
files. Measure latency, throughput, peak RSS, physical extent, WAL
bytes and durable commit separately for mixed workloads up to one
million rows and 30 columns, including nullable distributions and
small and unsupported controls against the actual preceding source.
