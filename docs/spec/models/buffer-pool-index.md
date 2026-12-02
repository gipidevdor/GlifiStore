# Indexed buffer pool metadata

- Status [I] implemented, deterministic resident directory refinement 2026-12-02
- Authority [GFS-PAGER-001](../../../engineering/project.json), [Foundation pager](../pager-foundation.md), [read staging](page-read-staging.md)
- Implementation [pool](../../../src/storage/buffer/buffer_pool.cpp) and [resident pages](../../../src/storage/buffer/resident_pages.hpp)
- Verification targets `tests/buffer_index_tests.cpp`, existing pager tests and a bounded native probe

## State, modes and ownership

The unchanged public pool handle and every live pin retain the same shared
state. The pool mutex orders every operation that edits frame descriptors,
the resident index, replacement metadata or the pool clock. Page byte
borrows and direct file coordination retain the Foundation pager contract.
The relation has the states `Constructing`, `Ready`, `Staging`,
`WritingBack`, `Installing` and `Poisoned`. Before successful creation,
there is no published state. Initially all frames are empty with zero pins
and zero recency. The capacity remains fixed.

Pools of up to eight frames use the linear metadata selection. Larger pools
allocate a bounded resident directory and one fixed-capacity candidate heap
at creation. Both modes choose the same frame and produce the same outcome
for each supported operation. Each nonzero resident ID occurs exactly once.
The [deterministic resident directory](#deterministic-resident-lookup)
uses zero-to-capacity-minus-one frame ordinals and a distinct empty marker.

The heap contains exactly the unpinned frames and orders them by ascending
`(last_use, frame_ordinal)`. Empty frames have recency zero. Each frame
tracks its candidate position or a pinned sentinel. A heap swap updates
both inverse positions. The top is the frame a linear reference would
choose, including the first frame ordinal on a tie. Pinned frames do not
participate, and releasing one after another in reverse order preserves its
last successful **pin** time. A change to an unpinned frame's recency during
invalidation moves the candidate toward the root.

## Transitions

| From | Guard and effect | To and outcome |
| --- | --- | --- |
| `Constructing` | Admit existing file and capacity. Reserve only bounded metadata and create empty frames. | `Ready`, or `limit` with no published pool on metadata allocation failure. |
| `Ready`, pin hit | Check existing file ID, clock and pin count admissions. On a transition from zero to one pin, remove the candidate from the heap. Advance the same clock and set frame recency. | `Ready`, existing resident frame and one owning pin. |
| `Ready`, pin miss | Check existing file ID and clock admissions. Choose the same minimum unpinned frame without editing directory, heap, recency or dirty state. | `Staging`, or `busy` with no I/O if all frames are pinned. |
| `Staging` and `WritingBack` | Apply the existing staged read and dirty writeback in that order. Failed preparation leaves membership, logical frame state and recency unchanged. Preserve the original error classification and poison effects. | `Installing`, `Ready` or `Poisoned`. |
| `Installing` | Remove the old resident entry, if any, while its ID is still stable. Remove the chosen candidate. Install verified bytes with one new pin, advance recency and install the new directory entry. | `Ready` and a pin. Metadata operations allocate nothing. |
| `Ready` or `Poisoned`, release | Release exactly the pin owned by the handle. Add the frame to the heap when its count reaches zero using its retained recency. | The same health state, with no I/O. |
| `Ready`, invalidate | Locate the page, reject `busy` if pinned, otherwise erase its resident entry and reset its recency and dirty state. Missing IDs, including zero, retain the existing no-op success. | `Ready`; no writeback. |
| `Ready`, flush | Existing pin admission, followed by writes in frame ordinal order and existing file synchronization. | Existing outcomes. Residency, recency and heap order stay unchanged. |
| `Poisoned`, pin, flush or invalidate | Preserve the existing `indeterminate` rejection. | `Poisoned`. |

## Bounds and refinement

At 4 KiB per page, the 64 MiB payload bound admits at most 16,384 frames.
Sixteen-bit ordinals and inverse heap positions can therefore use distinct
sentinels. The heap has at most 16,384 slots and is preallocated. Frame
payloads still allocate lazily. Staging and published page memory bounds
retain their existing limits. Both layouts preserve recency and pin-counter
exhaustion. The final shared owner releases cache metadata and the underlying
file. Tests exercise representative indexed and linear operations. Fault
exhaustion, platform durability and lock-free progress remain open.

## Deterministic resident lookup

The existing small-pool mode, candidate heap and serialized state transitions
remain the reference. For an indexed pool, let `F` be the frame capacity and
`M` the admitted maximum page ID from its backing file. The resident
directory uses one of two preallocated layouts selected during construction:

- If `M <= 3F`, store one 16-bit frame ordinal or the empty marker for each
  key `id - 1`. Every admitted lookup, install and erase touches exactly one
  directory entry.
- Otherwise, use a compressed binary trie of the admitted keys `id - 1`.
  Ordinals name fixed frame slots. Internal nodes record one discriminating
  bit and two children. Every internal node has two nonempty subtrees, and
  bit significance strictly decreases along every path. Search and lookup
  end at a frame whose current ID must equal the requested ID.
- The sparse layout folds the high byte of the admitted key into its low
  byte before masking the result to one optional residency hint. A hint is
  usable only if it names an admitted frame ordinal with the exact current
  ID. Otherwise the authoritative trie provides the result. Install
  replaces the hint; erase clears the hint only if it names the retired
  frame. The hint never participates in victim selection.

| Private directory transition | Guard, action and outcome |
| --- | --- |
| Create dense | The checked file extent is at most three times the frame count. Initialize all entries to the empty marker. |
| Create sparse | Reserve `F - 1` branch slots with a free-list entry in each inactive slot. Initialize the root to empty. |
| Search, erase or replace | A positive ID within the file limit maps to `id - 1`. Zero and IDs above the limit retain their existing pin error or invalidation no-op at the same gates. The dense entry is used directly. The trie tests the recorded bit at each branch and verifies the last frame ID. |
| Sparse install | No other frame has the new ID. Install directly into an empty root, or find the highest differing bit against the leaf reached by search. Splice one free node immediately above the first less significant branch on the same path. The stable frame ordinal remains the only leaf payload. |
| Sparse erase | The old ID still belongs to the frame. Remove its leaf and replace the parent link by the sibling link, then return the parent to the free list. Erasing the only leaf empties the root. |

`R` resident frames imply exactly `max(R - 1, 0)` active branches. Existing
membership is authoritative through staging and attempted writeback. An
installation removes the old mapping while the frame ID is stable and
installs the new one under the mutex before returning a pin. No indexed
transition allocates, performs extra I/O or changes replacement order. A
construction allocation failure remains an unpublished `limit` outcome.

Dense directory work is constant and retained directory extent at most
`6F` bytes. In sparse mode, the checked page cap admits at most 16 key
bits; search and erase visit at most that many branches, and insertion
visits at most twice that many. The bound is `O(log M)` independent of
the number of resident keys at a shared prefix. At most `F - 1` six-byte
branch slots are allocated. Three 16-bit branch words hold the two tagged
child ordinals and the discriminating bit. The preallocated hint array holds
`bit_ceil(2F)` ordinals and adds one checked candidate lookup.
The trie remains the authority for a hint miss, and is complete under every
ID distribution. The previous index could inspect `O(F)` entries in one
clustered lookup or erase. Under the maximum sparse extent, resident directory
and heap storage total up to 192 KiB, including up to 96 KiB more than the
previous index and heap. The existing heap still exposes its candidate in
constant time and updates in `O(log F)`. Flush still
checks the heap pin count, then traverses frame descriptors in ordinal
order to preserve the first failing write and synchronization semantics.

Refinement witnesses include the dense/sparse crossover, the highest
admitted ID, repeated insert/erase with shared prefixes, preservation
of a retained pin, dirty victims and rejected misses. Compare native
Release hit, churn, all-pinned, small-pool and metadata controls use the
same accepted answers against the preceding source.
[Native observations](../../../engineering/evidence/native-algorithm-bounds-local-2026-12-02/buffer/README.md)
