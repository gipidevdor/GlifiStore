# Compact V3 row-directory leaves

This refinement of [row pages](v3-row-pages.md), [directory packing](v3-row-directory-packing.md)
and [row-directory cursor](v3-row-cursor.md) retains the exact row identity,
version and location relation with a smaller representation.

The common `GVD3` prefix contains the same count, height and table identity.
Mode 0 at byte 7 retains the existing 48-byte leaf or 24-byte branch entries.
Mode 1 is admitted only at height zero. Its entry is 33 bytes: little-endian
RowId at offset 0, version at 8, one-byte location tag at 16, and two
little-endian 64-bit fields at offsets 17 and 25. For record locations,
the first field is `(page_id << 10) | slot` and the second is the complete
birth. The maximum admitted page ID fits 54 bits, and the maximum row
slot fits the low ten bits; checked nonzero values are required. Segment
locations hold their entire segment and ordinal. Tombstones have two zero
fields. Every location keeps the existing version, incarnation, owner,
order and non-self-link checks. No extra page or unbounded witness exists.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Private ascending leaf entries, admitted width | Check the same RowId, version and location guards in encounter order and encode the compact fields. | Complete canonical compact leaf or the original descriptor, extent or location rejection. |
| Checked page and mode 0 | Interpret the legacy fixed-width leaf or branch only after the ordinary prefix, exact extent and slot checks. | Existing lookup, branch or iteration behavior. |
| Checked page and mode 1, height zero | Validate the exact compact extent, every strictly ascending RowId and every checked location. | Immutable checked leaf view with decoded constant-time slot access. |
| Unknown mode, packed branch, malformed reference, ordering or extent | Decline before lending any location. | Corruption under the reached page's existing header, extent or location diagnostic. |
| Point mutation or append of a checked leaf | Copy its complete logical entries to the existing bounded private successor, re-encode compact leaf entries, split only when needed at the new admitted capacity and update the same branch fences. | Old and new leaves coexist under existing checked tree and root ownership. |

For `N` entries in one leaf, open costs O(N) verification and O(1)
borrowed retained state. Entry and key access are O(1), so lookup retains
O(log N) comparisons and one page per reached node. The fixed maximum
N increases to 494 from 339, bounded by the existing page payload. A
point update needs O(N) checked copy work and the existing O(H) path
pages for a directory height H. The branch capacity and worst-case height
remain the same. A contiguous builder of R rows emits `ceil(R/494)` leaves
and the same rounded branch layers, using one bounded leaf buffer. Earlier
leaves consume at most 339 entries and fit when copied. All possible old
segment ordinals and row versions fit the compact mode without a domain
restriction. Transfer and recovery retain canonical full-page logical frames, including exact reconstruction in compact resident mode.

Verify independent canonical bytes for all three variants in both modes,
maximum page/slot and segment coordinates, zero/malformed packed fields,
unknown modes, ordered fences and exact extent, branch routes, append at
old and new split boundaries, update and erasure with old and new pinned
epochs. Retain the common page fault and durability oracles and compare
native file size, write phases, query latency and residency against the
actual prior revision before qualifying the physical default.
