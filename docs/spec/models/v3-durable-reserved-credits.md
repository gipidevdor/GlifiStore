# V3 durable reserved-page credits [I]

- Authority [ADR 0032](../../adr/0032-v3-durable-reserve-credits.md) · [Storage v3](../storage-v3.md) · [Allocation profile](v3-allocation-leaves.md)
- Requirement `GFS-FINAL-PAGED-HTAP-001`

## Authority and state

The exclusive native file owner serializes the existing WAL commit and
recovery transitions. A checked RootSet can name at most 256 reserved
addresses. Ordinary commits introduce a credit with a complete canonical
Reserve frame at a fresh tail address. [Explicit page reclamation](v3-page-reclamation.md)
can issue the same credit through an independent checked transition for a
previously exposed address. Reserve carries its positive birth and database
identity and cannot serve a typed content reference. A successful commit
advances generation and installs the new credit set with the same root.

`Q = {Base, Preparing, Armed, Recovering, Installing, Confirmed, Rejected,
Indeterminate}`. This profile includes the empty credit set and uses the
same after-image WAL, anchor protocol and poisoning as the append-only
profile. Reusable and retirement tree transitions belong to their separate
refinement.

## Guards

| Transition | Guard and effect |
| --- | --- |
| Base to Preparing | Admit one strictly increasing after-image set from the stable base. Every old ID belongs to the base credit set. Check the original Reserve pages for those credits before arm. No base content or allocator ID is writable. |
| Preparing to Armed | Every tail ID has exactly one frame. A Reserve frame may introduce a new credit only in the tail. A consumed old credit has a non-Reserve frame with target birth. Validate the target RootSet and exact successor credit set. |
| Complete WAL to Recovering | The ordered checked frame prefix contains every old write and consists solely of base credits. The base root and its admitted metadata remain immutable throughout installation. Retained old credits still decode as Reserve. Consumed old credits can already have partially installed after-images. Durable base authorization, rather than their old bytes, bounds those writes. |
| Recovering to Installing | Target-born refs route through their exact frame, including reused addresses. Older refs cannot select the physical ID of a framed after-image. Missing targets, wrong births and wrong roles reject before a write. |
| Armed or Installing to Confirmed | The existing WAL sync, mode-specific durable anchor installation and WAL retirement acknowledge the exact target. A post-arm failure is indeterminate and poisons the owner. |

Target credits are exactly unconsumed stable base credits plus the Reserve
frames emitted at new tail IDs. The committed base RootSet reference,
catalog pointer and typed graph exclude its own credits. The reserve role
checks the complete frame and cannot satisfy an ordinary content locator.
No live or previously retired content becomes a credit in this profile.
Reusing a Reserve address does not mutate any owned typed content page.
Pinned bytes retain their physical incarnation and are never reused as
buffers for the replacement. The new birth prevents an old reference from
selecting the replacement.

## Ordered credit subtraction

Let `B` be the increasing base credit sequence, `C` the increasing
consumed sequence and `F` the increasing fresh tail sequence. Authorize
`C ⊆ B` before inspecting any Reserve preimage. Cursor state contains
the remaining suffixes of `B` and `C`. Visit the next base ID. If it equals
the first unconsumed entry of `C`, advance both cursors. Otherwise visit
that base ID as retained and advance the base cursor on success. A retained
ID is smaller than the next unconsumed ID of `C` whenever one remains.
These transitions emit `B ∖ C` in order, and any strategy failure terminates
at the same base ID as an individual membership lookup.

Commit checks every base Reserve before arming WAL. Recovery checks the
retained Reserve preimages by excluding `C`, since replay may already have
overwritten them. Target verification first checks cardinality, then
compares the same retained sequence against the decoded target prefix and
`F` against its suffix. Fresh IDs exceed every ID in `B`, so concatenation
is ordered. Reads, first-error precedence and the WAL protocol remain
the same. Each cursor pass visits at most `|B| + |C|` entries and holds
constant auxiliary state. Target suffix verification adds `O(|F|)) work.
The early authorization pass has a separate obligation before preimage I/O.

## Witnesses

Exercise creation and retention of new credits, noncontiguous consumption,
unframed or malformed credit transitions, replay with partial old-home
writes and rejection before arm. Check that the ordinary append-only byte
stream stays canonical and that the native existing returned-failure
schedule preserves its old and target outcomes.
[Native storage witnesses](../../../tests/paged_storage_tests.cpp)
