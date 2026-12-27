# Immutable BIGINT column blocks

- Status [I] implemented after prior review
- Requirement GFS-COLUMN-BLOCK-001
- Authorities [roadmap phase 06](../../roadmap.md), [column statistics](column-statistics-pruning.md)
- Scope internal block codec and scalar block selection
- Implementation [block codec](../../../src/storage/column/bigint_column_block.cpp)
- Witness [native block tests](../../../tests/column_block_tests.cpp)

## Owners, states and modes

The producer borrows a live `ColumnVector<const std::int64_t>` and owns the
returned encoded vector. The decoder borrows immutable bytes from an owner.
A view can share its borrow across readers while the bytes stay immutable
and the owner remains live. Mutating or destroying the owner ends that
borrow. No codec state participates in transaction publication. The
[V3 BIGINT column page](v3-bigint-column-page.md) defines the page-level binding.

Let `M=(Q,D,Σ,→,Q0,Inv,Out)` follow the
[operational model](../operational-model-v1.md). Encoding starts in `Input`,
then counts the admitted rows and chooses the base and width in `Plan`.
Once exact output storage is available, `Emit` initializes its bytes and
returns the new owner in `Ready`. Decoding starts in `Unchecked` and returns
a borrowed view in `Checked` after validating the complete block. Rejection
creates no owner or view. Dense and nullable validity are encoding modes.
A checked view supports repeated reads and filters without transitions
that mutate the source.

Input contains 1 to 256 logical rows. An empty input validity span admits all
rows. A nonempty input validity span contains exactly `ceil(rows/64)` words,
with zero bits outside the logical row range. Bits set to one mark non-NULL
rows. Integer storage in NULL lanes is ignored. Outputs always use valid
lanes in their original ordinals. An input bitmap with all logical bits
valid encodes identically to an omitted bitmap.

## Block representation

`rank(v) = uint64(v) XOR 2^63`, where the unsigned conversion is modulo
`2^64`. This maps signed order bijectively to unsigned order. `base` is the
minimum non-NULL rank, or zero for an all-NULL block. Each non-NULL row
stores the nonnegative difference `rank(v) - base`. NULL rows store zero.
The width is the bit width of the greatest difference, including zero width
when every valid value equals the base or when there are no valid rows.
The difference of the signed extremes requires exactly 64 bits.

| Offset | Width | Meaning |
| --- | --- | --- |
| 0 | 4 bytes | ASCII `GCB1` |
| 4 | 2 bytes | Logical row count, little-endian |
| 6 | 1 byte | Delta width in bits, 0 through 64 |
| 7 | 1 byte | Validity mode, 0 for all valid or 1 for a bitmap containing at least one NULL |
| 8 | 8 bytes | Base rank, little-endian |
| 16 | `ceil(rows/8)` bytes in nullable mode | Validity bits from least to most significant in each byte |
| following | `ceil(rows*width/8)` bytes | Fixed-width deltas, first row and least significant bit first |

Payload and bitmap trailing padding bits are zero. Input bytes must end at
the final described byte. A checked view has a zero delta in at least one
valid lane unless it is all NULL. Every valid delta fits in
`UINT64_MAX - base`. Width is minimal for the observed deltas. An all-NULL
block has base and width zero. Those rules give an exact canonical encoding.
Block validation checks the entire extent, at most 2096 bytes. No object
representation or architecture-specific memory layout enters the encoding.
The codec checks canonical structure and relies on its container for
payload integrity.

## Transitions

| State and event | Guards and actions | Outcome |
| --- | --- | --- |
| `Input`, encode | Validate row and bitmap extent and padding. Scan valid lanes for min/max. Compute and bound bitmap, packed data and output extents. | `Plan`, `invalid_argument` for invalid shape or `limit` for over-capacity. The borrowed input is unchanged. |
| `Plan`, allocate | Allocate exactly the planned size into a byte vector. | `Emit` or `limit` on allocation failure. |
| `Emit`, fill | Write explicit LE header fields, validity and deltas. Set padding to zero. | `Ready` with the complete owner. The function publishes no block before return. |
| `Unchecked`, open | Validate the tag, counts, mode, exact extent, padding, every delta's admissibility and min/max canonicality. | `Checked` with borrowed vector metadata or `corruption`. The bytes are unchanged. |
| `Checked`, value | Check the index and validity bit. Decode the fixed-width rank difference for a valid lane, then map the rank back to a signed integer with range-safe arithmetic. | Value, NULL, or `invalid_argument` for an index outside the block. |
| `Checked`, selection | Evaluate an inclusive signed lower and upper bound against valid lanes. Compare rank differences within the representable interval. Reversed bounds produce an empty set. | Four 64-bit words with original ordinals selected and all unused bits zero. |

Encoded bit offsets fit a bounded `size_t` expression after admission.
Packed reads and writes use shifts strictly below 64. Selection and access
allocate nothing on success. All API calls are
bounded and synchronous, with no internal retry, asynchronous work or I/O.
Cancellation and file recovery belong to callers. Allocation of diagnostics
follows the existing error interface.

## Wide packed reads and exact full-range selection

Status [I] implemented and locally exercised after prior review. The existing states, modes, errors,
admission order and canonical bytes govern this refinement.

- In admitted shape, a nonzero-width row begins inside the packed extent
  and all its bits fit. A width-1 delta reads only its containing byte.
  Wider rows read the low little-endian window with the existing bounded
  codec when at least eight bytes remain. If fewer bytes remain,
  assemble only that available suffix into the low word. Remove the initial
  bit offset. Only when the admitted row crosses the low word, read the
  ninth byte and shift it into the vacated high bits. Crossing entails a
  nonzero bit offset and guarantees an in-bounds ninth byte. The shift uses
  the low six bits of its distance, equal to the full distance in this
  admitted case. Mask to the
  row width. Width 0 consumes no bytes; width 64 admits the whole word.
- Range admission continues to reject reversed or disjoint bounds before
  scanning. If the admitted interval covers the exact minimum and maximum
  valid ranks, select every valid ordinal. For dense blocks construct the
  row mask from the checked row count. For nullable blocks copy the
  already-validated bitmap by its little-endian word order. Tail bits stay
  zero. This is also the complete selection transition for constant blocks.
  A partial range over width-1 deltas can match only zeroes or only ones.
  Ordinals in the packed delta bitmap are the same as validity positions.
  Intersect validity with the delta bitmap when matching ones and with its
  complement when matching zeroes, keeping every unused bit zero.
  Every other range continues to compare individual valid deltas and
  accumulates the boolean comparison into its output bit.
- No new allocations, ownership, mutable state or unchecked reads enter
  validation, random access or filtering. A full-size word load cannot
  extend past the input, even when the borrowed block terminates at its last
  logical byte or starts at an unaligned address. General packed encoding
  retains the bytewise writer.
- Refinement compares scalar results and diagnostics at every bit width,
  offset and bitmap boundary. Matched native measurements must show a
  benefit on a declared bounded workload before default admission.

## Grouped seven-bit partial selection

Status [I] implemented after prior review. The existing checked view, grouping-independent
encoding, and scalar selection define the reference transition and outcomes.

| State and event | Guard and action | Outcome |
| --- | --- | --- |
| `Checked`, grouped selection | The admitted bounds partially overlap the valid delta range and the width is seven. Peel every complete group of eight consecutive rows from its exact seven-byte little-endian extent. Compare the unpacked deltas and preserve validity. Resume the reference row loop for fewer than eight remaining rows. | The same four ordinal mask words as the reference for an identical checked view and bounds. |

Rank admission already gives `0 <= lower_delta <= greatest_delta <= 127` when
this branch is entered. The upper bound can be saturated at 127. Every group
starts at an integral byte and mask position. The group reads exactly seven
bytes and does not inspect a following byte or the inactive tail. A mask
insertion shift is a multiple of eight in the range 0 through 56. In nullable
mode, use the single already-checked validity byte covering the group.

The portable grouped kernel inserts a zero above each seven-bit packed delta
to form eight byte lanes. Apply a high-bit sentinel in each unsigned lane
before subtraction. The lower-bound difference is `128 + delta - lower` and
the upper-bound difference is `128 + upper - delta`. Each is between 1 and
255, so there is no borrow between lanes and its high bit indicates the
corresponding inclusive comparison. Intersect the high bits and compact them
in ordinal order into an eight-bit mask. For multiplication-based compaction,
the product positions for different lane and weight pairs are distinct
before unsigned truncation, and only the matching lane and weight pairs
contribute to bits 56 through 63.

Preserve the admission order, all other widths, unused bits, owner lifetime,
and the encoded bytes. There is no allocation, mutation, new failure, or
persistent state. Compare independent per-row signed masks on dense and
nullable exact extents before, on and after an eight-row boundary, including
an unaligned block, reversed bounds, bounds below the base, equal bounds, and
an upper bound above the greatest seven-bit delta. Reuse the paired native
codec probe and compare exact fixture digests. The grouped path enters the
default after retaining the measured benefit for the declared seven-bit
partial-selection workload.
[Native results](../../../engineering/evidence/bigint-select-packed-metal-local-2026-11-30/README.md)

## Partial selection of byte-aligned deltas

Status [I] implemented refinement for 8-, 16-, 32- and 64-bit deltas. The
reference is selection from a checked block using exact unsigned deltas
and its validity bitmap.

| State and event | Guard and action | Outcome |
| --- | --- | --- |
| `Checked`, byte-aligned partial selection | The closed bounds partially overlap the checked block range. Admit one-byte deltas at any block length and 2-, 4- or 8-byte deltas at 16 rows or more. Saturate the upper bound at the greatest present delta before narrowing. A little-endian macOS ARM64 build with NEON can use the specialized path. | The same four ordinal mask words as the scalar reference. |
| `Selecting`, complete vector | At least 16 bytes remain in the current group of at most 64 rows. Load exactly 16 byte-addressed bytes, compare unsigned lanes with both inclusive bounds and convert true lanes into distinct ordinal bits. | Append only the bits corresponding to those rows. |
| `Selecting`, word completion | A partial vector is handled by fixed-width little-endian reads within its exact extent. Intersect the comparison word with the matching validity bytes when present. | NULL and padding lanes remain unselected. |

Byte-aligned partial selection is read-only and allocates no memory. The
caller keeps the checked view live and immutable. Every mask insertion and
lane read lies within the active word and the encoded payload. Dense validity
means every present ordinal is eligible. Width, rank checks, full-range and
empty-range decisions, and canonical validation remain in the checked view.
Short blocks with wider deltas and other targets follow the existing scalar path. The NEON mode
uses unsigned comparison masks and power-of-two lane
weights followed by reductions, with no row-dependent control branch in a
complete vector. Both produce the same bytes as the existing selection mask.

Default admission requires independent signed-value oracles with unaligned
exact-size buffers, signed extremes, upper saturation, NULLs and word/vector
tails, plus paired native Release measurements across the routed widths.
[Native results](../../../engineering/evidence/macos-neon-branchless-local-2026-11-30/README.md)

With fewer than 16 one-byte deltas, the same path uses byte reads and
combines both comparisons into the ordinal mask before applying validity.
Paired native measurements cover the dense, nullable and sparse shapes.
[Short block results](../../../engineering/evidence/native-review-iteration-local-2026-11-30/README.md)

### Native seven-bit lane selection

Status [I] implemented and locally exercised after prior review.

The checked seven-bit partial-range state can use the existing split-byte
NEON loader on an admitted little-endian macOS arm64 target. Admit only
blocks with at least 64 rows. A native group contains 16 rows. The packed
extent and the unsigned interval have already been checked. The range
never includes a delta greater than the greatest present delta.

| State and guard | Transition and outcome |
| --- | --- |
| `Checked`, admitted seven-bit partial-range request | Gather at most two contributing bytes per lane from each complete 14-byte group and discard the high bits. A group begins at a whole byte and at a 16-row boundary. |
| `Selecting`, group or tail | Compare the unsigned lanes to the inclusive bounds and pack them into the four ordinal words. Check individual tail lanes within the same exact extent. |
| `Selecting`, words complete | Apply the checked validity bitmap to the resulting words. Return exactly the matching present rows. |
| `Checked`, native path unavailable or short extent | Use the existing grouped portable selection. |

The last complete lane uses byte 13 of its group and its next gathered
byte cannot contribute after the delta mask. Every tail access follows
from the packed extent. Inputs remain borrowed and immutable and the
selection has no allocation or failure transition. Verify exact masks
with signed independent comparisons for dense and nullable inputs,
unaligned extents and group boundaries. Activate the native branch only
with paired Release benefit including short and ordinary-width controls.
[Native results](../../../engineering/evidence/native-block-suffix-local-2026-12-01/README.md)

## Dense delta encoding and validation

Status [I] implemented refinement of the existing dense mode. The scalar
encoder and row-ordered validator define the reference outcomes.

| State and event | Guard and action | Outcome |
| --- | --- | --- |
| `Emit`, dense payload | Planning chose dense mode and width 8, 16, 32 or 64. Subtract the planned base and write each delta as an unsigned little-endian lane of exactly that width. Width zero has an empty payload. | The same canonical bytes and owner as the reference. |
| `Unchecked`, dense validation | Header, exact extent and padding pass. Width zero has an implicit zero delta at every admitted row. At width one, count the set bits in the packed words, including the already zeroed padding. For widths 8, 16, 32 and 64, reduce the minimum and maximum of the exact little-endian lanes. | The same base witness and greatest delta as the reference if the maximum fits. |
| `Unchecked`, dense overflow | The greatest delta exceeds the admitted unsigned rank headroom. At width one, the first nonzero packed word identifies the first set ordinal by its trailing zeros. At a byte-aligned width, walk the same lanes in ordinal order to identify the first overflowing delta. | The reference corruption diagnostic and ordinal, before the canonicality checks. |

Lane size is positive and the checked payload contains exactly one lane
per row. Planning bounds each subtraction before narrowing to the chosen
width. The dense validator needs a minimum of zero for the base witness
and the maximum for both headroom and minimal width. A one-bit bitmap
has a base witness exactly when there are fewer set bits than rows. The
greatest delta is one exactly when at least one bit is set. It never forms an
overflowing sum. Explicit all-valid input bitmaps can use the dense emitter
after planning. Nullable and other widths continue with the row-ordered
reference paths, including the first NULL-payload error. No new owner,
allocation, alignment requirement or external API enters the refinement.

Compare exact bytes to the independent per-bit encoder and values to the
signed scalar oracle. Exercise all routed widths with unaligned exact
extents, different headroom, absent base witnesses and competing overflows.
Paired native results record exact canonical bytes and separate dense and
nullable workloads. [Native results](../../../engineering/evidence/native-audit-cycle-local-2026-11-30/README.md)

## Nullable constant and one-bit validation

Status [I] implemented and locally exercised after prior review. Owner,
admission and canonical representation
stay governed by the existing block model. Nullable validity retains its
least-significant-bit-first ordinal order.

| State and event | Guard and action | Outcome |
| --- | --- | --- |
| `Unchecked`, nullable width at most one | Header, exact extent and both paddings passed. The logical row count is at least 64. Visit successive validity words and the corresponding delta words, using logical zeroes for width zero. Popcount validity for present rows. The bitwise intersection of present positions and zero deltas supplies the base witness. The presence of a set delta supplies the greatest delta. | Run the existing canonicality checks with the same summary. Shorter blocks retain the row scan. |
| `Unchecked`, invalid nullable delta word | A set delta at an absent ordinal is corrupt. If rank headroom is zero, a set delta at a present ordinal overflows. Identify the earliest error across the current word by selecting the low set bit from the union and classify it using validity. | The same first corruption diagnostic and ordinal as the row validator, before canonicality. |

The bitmap spans are admitted to hold exactly the declared rows. Validation
guards the final partial word by its actual byte extent. An invalid word
exits before its summary can become observable. The refinement introduces
no new allocation, alignment condition or persisted state. Encoding and
range selection retain their existing paths.

Required witnesses compare exact encoded bytes and scalar values for every
width, the distinct first diagnostics for competing NULL and overflow
errors across bitmap boundaries, all-NULL and explicit all-valid bitmap
inputs, and exact final extents under sanitizers. Pair native Release codec
measurements across widths and validity shapes before default admission.

## Selection from packed two- and four-bit deltas

Status [I] implemented refinement of checked partial selection on little-endian
macOS arm64 with NEON. The scalar row comparison defines the reference result.

| State and event | Guard and action | Outcome |
| --- | --- | --- |
| `Checked`, packed selection | Bounds partially overlap the block and its delta width is two or four bits. Saturate the upper delta bound at the greatest present delta before narrowing. | Exactly the reference selection bits. Other targets continue through the existing scalar selection. |
| `Selecting`, complete vector | Each 16-byte load supplies 64 two-bit deltas or 32 four-bit deltas in the current selection word. Lookup the mask for each low and high nibble, then pack the masks in byte and bit order. | The matching ordinal bits for the complete vector. |
| `Selecting`, finish | Read the containing byte only for each remaining row, extract its exact fixed-width field and compare it. Intersect each mask word with the matching validity bits when present. | The original four-word result with inactive tail bits zero. |

The nibble table maps each possible nibble to the inclusive comparison for
its one four-bit delta or two two-bit deltas in lower-to-higher bit order.
The unsigned byte difference from the lower bound is within the admitted
interval width precisely for matching values. A difference below the
lower bound wraps above the interval width. Nibble masks therefore fit
in at most two bits. Consecutive groups occupy distinct output positions
under even/odd rearrangement and shift-insert. Each full word uses exactly
16 or 32 input bytes and each full validity word uses eight. Ordinal counts,
not the number of padding bits in the last byte, limit the tail. The existing
block owner, validated extents, empty-range and full-range routes govern the
operation. The refinement introduces no allocation, mutation or new outcome.

Verify every valid interval for both widths with signed values, dense and
nullable fixtures, unaligned exact extents and boundaries around complete
mask words. Retain matched native Release timings for the routed shapes
and short scalar controls before default admission.
[Native results](../../../engineering/evidence/native-crc32c-local-2026-11-30/hardware-expansion.md)

## Selection from packed three-, five- and six-bit deltas

Status [I] implemented refinement of checked partial selection on little-endian
macOS arm64 with NEON. Empty and full results and the signed-to-delta bound
checks precede admission. The admitted small unsigned interval defines the
same reference selection as the scalar row comparison.

| State and event | Guard and action | Outcome |
| --- | --- | --- |
| `Checked`, split-byte selection | A partial range, at least sixteen rows and width three, five or six admit the specialized kernel. Clamp the upper bound to the greatest checked delta. | Bounds are representable as byte values. Shorter blocks and other targets continue through scalar selection. |
| `Selecting`, complete group | At least sixteen rows remain. Read the exact six-, ten- or twelve-byte extent into the low byte lanes of a zero-filled register. Gather the two byte lanes for each field using fixed index patterns, shift them in opposite directions and mask to the width. Compare unsigned delta lanes and compact match bits into the output word. | One sixteen-bit mask in logical order, with no row-dependent branch. |
| `Selecting`, tail | Decode only the containing byte, plus the following byte when the admitted field crosses the boundary. Compare the exact field and insert only its ordinal bit. Mask every output word with validity when present. | The original four-word result and cleared inactive tail bits. |

Group starts occur at byte boundaries and at multiples of sixteen ordinals,
so no complete sixteen-bit mask crosses a result word. Lane `i` starts
at bit `i * width`. Its low byte is shifted right by that bit offset
modulo eight. Its next byte is shifted left by the complementary distance.
The low-width mask leaves precisely the two pieces of the field. The
unused next byte after the final group field is zero-filled. A tail field
crosses only when the exact checked input includes its following byte.
No new ownership, memory mutation, allocation or outcome enters the path.

Verify every valid interval under signed rank mapping with dense and nullable
fixtures. Check vector and ordinal-word boundaries, unaligned exact ends and
other-width controls. Retain matched native Release timings before admission.
[Native results](../../../engineering/evidence/native-darwin-audit-local-2026-11-30/README.md)

## Nonnullable tile reconstruction

| State and guard | Action | Outcome |
| --- | --- | --- |
| Checked, dense block with an exactly sized native destination | Require an absent validity bitmap. Reconstruct the verified minimum rank plus each admitted delta, flipping the sign-bit ordering through the ordinary rank decoder. For a zero-width block fill the constant. Dispatch byte-aligned widths once to their typed little-endian lanes. Other widths use the original packed-delta reader. | All values in their original row order. No allocation or per-row Result/validity transfer. |
| Nullable block or destination extent differs | Reject before copying any cells. | Invalid argument. The ordinary nullable value reader remains responsible for nullable blocks. |

Opening the checked view already validated every delta, extent, sign-rank
headroom and unused bit. The additions therefore cannot overflow the
unsigned rank domain even at the signed extremes. Reconstruct exactly
one value per admitted ordinal with O(R) time, O(1) scratch and no extra
I/O. Byte-aligned loops permit native vectorization without changing
wire byte order or introducing architecture-dependent bytes. The scalar
`value_at` path remains the equivalence oracle for every checked bit
width, unaligned exact extent and short tail. No inactive lane is read.

## Refinement witnesses

- Exact byte golden for a mixed signed/NULL block and canonical re-encoding.
- Decode and inclusive selection agree with an independent dense scalar
  reference across constant, monotone, signed extremes and nullable blocks.
- Validate every bit width from 0 to 64 with unaligned deltas, exact bitmap
  boundaries and a maximum-sized block.
- Reject malformed tag, header, bounds, overflow, trailing or truncated
  bytes, padding, noncanonical nulls and nonminimal width. Recoverable errors
  return through `Result` without changing borrowed bytes.
- Report the native tests, source identity and bounded cases in evidence.
  Engine integration, format adoption, query SIMD and performance claims
  require their own design and evidence.
