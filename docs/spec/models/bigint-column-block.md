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
borrow. No codec state participates in transaction publication. The v2 SQL
catalog continues encoding its existing typed cells.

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
  logical byte or starts at an unaligned address. Encoding retains the
  existing bytewise writer.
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
