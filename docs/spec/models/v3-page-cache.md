# Bounded immutable v3 page cache

- Status **[I]** optional read path on the append-only v3 file owner.
- Requirement `GFS-V3-PAGE-CACHE-001` under the v3 paged ownership gate.
- Composition [v3 file foundation](v3-file-foundation.md) and [final page ownership](final-paged-htap.md).

## States, owners and bounds

`File` owns a cache for its immutable committed page images. Calls on `File`
retain its existing external serialization contract. `read_page` keeps its
checked copy contract. `pin_page` uses the cache. A pin owns one immutable
image, can move, and releases one admission count on destruction. Its byte
span borrows from a live lvalue pin. The expression that requests a span
from a temporary pin is rejected at compile time. The image and admission counter can outlive the
file owner. Pins can be read or released independently on other threads.
Moving or destroying a pin while another caller uses its borrowed span
violates the pin lifetime precondition.

The ordered resident set starts empty. It is local to one file identity and
stores full `(page ID, birth)` references, validated page roles and immutable
images by least to most recent use. Preset limits admit 1 to 4,096 frames
(64 MiB of image bytes) and 1 to 4,096 live pins. Defaults are 64 frames and
256 pins. A capacity of at most 16 frames uses resident order alone.
Larger capacities also maintain an ordered index from complete page references
to stable resident nodes. The index and residents represent the same set,
including entries with the same page ID and different births. Serialization admits at most
one staged image outside the resident set. The first `pin_page` request
allocates frame and pin state on demand. Pin releases use a counter
independent of cache/file lifetime. Its atomic
updates count owners, with no mutable image publication through the counter.

## Guards and transitions

| Source and call | Guard and effect | Outcome |
| --- | --- | --- |
| Opening or creating, setup | Require both cache limits within their admitted intervals before native file admission. | `invalid_argument` for an invalid setting. |
| Healthy, request | Check the current anchor bounds, a positive page ID and birth, and the pin budget. | Continue, or return `invalid_argument` for bad bounds and `busy` on pin exhaustion. |
| Poisoned, request | Check owner health before using resident entries. | Return `indeterminate`; existing pins retain their images. |
| Resident hit | Require the checked role to equal the requested role. Move the entry to the most recently used position and issue a pin. | Pin, or `corruption` with the resident order unchanged. |
| Miss, capacity available or evictable | If full, select the oldest image with no pin. Stage the read and validate identity, ID, birth, role and checksum through the checked file reader. Admit a cache node and pin before discarding the victim. | Issue the pin. An allocation failure returns `limit`. A read or verification failure propagates its outcome. Rejection preserves residents and order. |
| Indexed miss, installation | Stage the resident node, then index its complete reference. Discard the staged node if index allocation fails. Remove a selected victim from both structures only after installation succeeds. | The original victim and resident order survive an allocation failure. |
| Miss, no victim | Every resident image is pinned. | Return `busy` without starting I/O. |
| Reused physical ID, commit installed | Remove every resident incarnation of each reused ID after the existing synchronized writes succeed. Preserve the relative order and bytes of all other residents. | Issued pins retain their images. Removal performs no allocation. |
| Pin moves or releases | Moving transfers the admission. Release discards the image owner before decrementing the admission count. | A moved-from pin has an empty view. |
| File closes | Release its cache and native handles. | Live pins retain only their own immutable images and the shared counter. |

`anchor()`, `pin_page()` and the preflight guards of `read_page()` preserve
their selected outcome if optional diagnostic text cannot allocate. On
exhaustion, return an empty diagnostic with the same code. A known
`indeterminate`, `invalid_argument`, `busy` or role/credit `corruption`
therefore preserves its guard precedence. The typed-read boundary and the
cache transfer any returned checked-read error without an allocating copy.
A `bad_alloc` during miss preparation maps to `limit`, including exhaustion
in a lower-level read before it returns an error. Staging and index failures
leave prior residents and recency intact. A rejected copy read leaves its
destination unchanged. Handling diagnostic exhaustion has constant additional
work and space.

A staged read becomes visible only after validation. Exclusive append-only
ownership prevents later writes to any resident incarnation. Foreign edits to
the underlying file violate the file-owner precondition. A copy read still
uses the native checked reader, independent of the cache. This cache is an
append-only refinement. The final concurrent root registry, authorization of
reused addresses and multiple in-flight faults remain separate obligations.

Let `F` count resident frames, `P` live pins, and `W` reused page IDs.
An indexed hit uses `O(log(F+1))` comparisons and constant-time list
relocation. The bounded small path visits at most 16 residents. On a
full-cache miss, the victim search preserves the original observations
of each resident's pin count. With quiescent pin ownership it inspects
at most `min(F, P + 1)` residents. Across concurrent pin releases, it
visits at most `F` residents without waiting. Checked I/O and allocations
on miss keep their separate bounds.
For indexed reuse, locate each reused page ID by its lower bound and erase
its `K` resident incarnations in `O(W log(F+1) + K)` amortized work
including removal. The index adds one node per resident and uses no
proportional capacity allocation before a first pin.

## Verification obligations

Exercise a hit, role and incarnation rejection, a failed staged read with an
unchanged resident, deterministic eviction, independent frame and pin limits,
cross-thread release, and retained bytes after file destruction. A returned
armed error must poison new pins while leaving previously issued pins valid.
The [native storage fixture](../../../tests/paged_storage_tests.cpp) exercises
these transitions, including a concurrent pin release, exhausted diagnostics
on healthy rejection, failed miss allocation and the poisoned owner after each
injected commit interruption.
