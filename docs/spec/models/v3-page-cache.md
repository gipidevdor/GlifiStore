# Bounded immutable v3 page cache

- Status **[I]** optional read path on the append-only v3 file owner.
- Requirement `GFS-V3-PAGE-CACHE-001` under the v3 paged ownership gate.
- Composition [v3 file foundation](v3-file-foundation.md) and [final page ownership](final-paged-htap.md).

## States, owners and bounds

`File` owns a cache for its immutable committed page images. Calls on `File`
retain its existing external serialization contract. `read_page` keeps its
checked copy contract. `pin_page` uses the cache. A pin owns one immutable
image, can move, and releases one admission count on destruction. Its byte
span borrows from that pin. The image and admission counter can outlive the
file owner. Pins can be read or released independently on other threads.
Moving or destroying a pin while another caller uses its borrowed span
violates the pin lifetime precondition.

The ordered resident set starts empty. It is local to one file identity and
stores full `(page ID, birth)` references, validated page roles and immutable
images by least to most recent use. Preset limits admit 1 to 4,096 frames
(64 MiB of image bytes) and 1 to 4,096 live pins. Defaults are 64 frames and
256 pins. Metadata has one node per resident. Serialization admits at most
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
| Miss, no victim | Every resident image is pinned. | Return `busy` without starting I/O. |
| Pin moves or releases | Moving transfers the admission. Release discards the image owner before decrementing the admission count. | A moved-from pin has an empty view. |
| File closes | Release its cache and native handles. | Live pins retain only their own immutable images and the shared counter. |

A staged read becomes visible only after validation. Exclusive append-only
ownership prevents later writes to any resident incarnation. Foreign edits to
the underlying file violate the file-owner precondition. A copy read still
uses the native checked reader, independent of the cache. This cache is an
append-only refinement. The final concurrent root registry, authorization of
reused addresses and multiple in-flight faults remain separate obligations.

## Verification obligations

Exercise a hit, role and incarnation rejection, a failed staged read with an
unchanged resident, deterministic eviction, independent frame and pin limits,
cross-thread release, and retained bytes after file destruction. A returned
armed error must poison new pins while leaving previously issued pins valid.
The [native storage fixture](../../../tests/paged_storage_tests.cpp) exercises
these transitions, including a concurrent pin release and the poisoned owner
after each injected commit interruption.
