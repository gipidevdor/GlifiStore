# Storage byte checks and pager bitmap selection

- Status: implemented after prior review on 2026-11-29
- Requirements: GFS-PLATFORM-001, GFS-STORAGE-001, GFS-PAGER-001, GFS-PAGE-WAL-001
- Authorities: [platform boundary](platform-boundary.md), [pager format](../pager-foundation.md), [container v2](../storage-v2.md), [snapshot checksum](snapshot-checksum-selection.md)

These synchronous refinements borrow fixed-extent immutable byte ranges. The
pager retains ownership of its bitmap and file. The snapshot and index
validators retain their original decode order and diagnostics. Page identifier
zero denotes an empty bitmap in the reopen search.

## Modes and guarded transitions

The initial state is `admitted`, with a validated byte range, or validated
allocation metadata selected by the pager. A checksum or search enters
`scanning` with a cursor bounded by the input. Each scanning step advances
the cursor within that bound or returns a result. Local terminal outcomes are
`checksum`, `zero`, `nonzero`, `id` and `empty`. The enclosing format reader
continues using its existing checked error or success transition.

| From and guard | Action and outcome |
| --- | --- |
| Checksum, admitted `PageFile` metadata slot, header or payload | Apply the existing Castagnoli adapter to the byte span. For a stored checksum field, logically replace its four bytes with zero before comparing. Write uses an initialized zero field and stores the resulting CRC in little-endian order. |
| Padding search, eligible macOS arm64 with NEON and at least 64 bytes left | Load four readable 16-byte slices, OR their lanes, reduce to one nonzero predicate. Return false for a nonzero block or consume all 64 bytes. |
| Padding search, at least 16 bytes left in native mode | Test one readable vector for zero and either return false or advance. |
| Padding search, portable mode or short native tail | Test each remaining byte, short-circuiting on a nonzero byte. Advancing to the end, including an empty input, returns true. |
| Pager allocation, healthy metadata with a free id | Skip complete bytes equal to `0xff`. The least significant zero bit of the first byte with a free bit gives the existing smallest free id. Pass that id to existing record and metadata publication. |
| Pager reopen, chosen validated metadata | Skip trailing bitmap bytes equal to zero. The most significant set bit of the last nonzero byte gives the existing highest allocated id. An all-zero bitmap has no allocated id; otherwise apply the existing file-extent check. |

NEON selection is determined at compile time by target OS, ISA and the compiler
feature macro. The CRC adapter has its existing separate CRC feature guard.
The portable bitmap selection takes the same path on every target.

## Invariants and composition

- CRC and reserved padding describe wire-format bytes. Native and reference
  paths must return identical results and keep storage bytes, checksums, format
  acceptance, error precedence and sync order equivalent. The pager continues
  to set poison on header/payload corruption according to its existing model.
- After advancing the padding cursor, each consumed byte was zero. A wide
  load stays within a checked full chunk and assumes no natural alignment.
  OR reduction preserves the logical disjunction of all bits, including any
  corrupt byte in every lane. The helper exposes only a Boolean outcome.
- Equal-sized logical page images need only compare their shared range.
  Differing extents have a single remaining suffix, which must be all zero
  for the images to compare equal.
- Bitmap bytes are ordered by increasing page id, low bit first, with page 0
  reserved. Decode rejects set bits beyond `max_pages` and checks recorded
  cardinality. The first-free scan only runs when cardinality is less than
  `max_pages`, so its result exists inside the valid bits, even in the partial
  final byte. The last-used scan can return no id for an empty bitmap. A
  result's byte index multiplied by eight and its bit offset are bounded by
  the 65,536-page admission limit.
- Existing external serialization and span lifetimes apply. No load or access
  retains its input, aliases mutable shared state, allocates or performs I/O.
  Format readers keep all bounds checks before extracting the relevant spans.

## Verification obligations

Compare the zero predicate against a bytewise oracle at empty inputs, around
full-vector and four-vector boundaries, misaligned starts and every nonzero
lane. Cover normal pager reads at each supported size, stored wire field CRC
against a portable oracle, and original header/payload corruption outcomes.
Exercise empty and sparse bitmap reopen, partially occupied final bytes, a
hole within a full-byte prefix and truncation beneath the highest occupied
record. Verify malformed reserved bytes remain rejected in snapshot and both
index page formats through existing corruption tests and a pager corruption
fixture with recomputed CRC.

The Foundation, Storage, Page and Index Branch suites passed under Apple
Clang ASan/UBSan. The native Release benchmark separates hot payload reads,
sparse pager reopen, a short snapshot reopen and isolated sparse index views.
The evidence covers the tested Apple M4 target and the declared fixtures.
