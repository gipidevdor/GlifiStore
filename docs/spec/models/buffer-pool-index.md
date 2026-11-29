# Indexed buffer pool metadata

- Status [P] prior model, 2026-11-30
- Authority [GFS-PAGER-001](../../../engineering/project.json), [Foundation pager](../pager-foundation.md), [read staging](page-read-staging.md)
- Implementation target `src/storage/buffer/buffer_pool.cpp`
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
The directory uses zero-to-capacity-minus-one frame ordinals, a distinct
empty marker and integer mixing for its home slot. A power-of-two directory
with at least twice the frame capacity supplies an empty slot for every
probe. Linear probing checks keys in existing frame descriptors. Erase
backward-shifts exactly the entries whose probe interval contains the hole,
using circular distances, and leaves the final hole empty. No tombstone
accumulates.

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
Sixteen-bit ordinals and inverse heap positions can therefore use a distinct
sentinel. The power-of-two directory has at most 32,768 slots. The heap has
at most 16,384 slots, and buffers for both are preallocated. At maximum
capacity the two arrays own at most 96 KiB, plus one inverse position per
frame. At any indexed capacity they reserve fewer than six ordinals per
frame in total. Frame payloads still allocate lazily. Staging and the
published page memory bounds are unchanged.

A directory probe is bounded by its capacity even for collisions. Common
lookup requires few probes. Candidate selection is constant time and heap
maintenance requires logarithmic work. Both modes preserve exact recency
counter and pin-counter exhaustion. There are no new waits, retries,
publication mechanisms or persistence effects. An existing poison state
remains inaccessible after release; reclaiming the final shared owner
releases cache metadata and the underlying file as before.

Refinement obligations compare results with an exact linear LRU oracle
through repeated hits, mixed pin lifetimes, invalidation and wraparound
clusters. Failures must preserve victim contents, recency and ordering.
Native Release hot-hit, full miss/churn and tiny-pool samples must record
matched fixtures and metadata or available RSS observations before default
performance admission. Tests do not establish lock-free progress,
adversarial hash performance, allocation fault exhaustion or storage
durability.
