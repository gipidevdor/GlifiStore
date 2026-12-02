# Bounded independent pager free-page selection

The [independent pager](storage-foundation.md#independent-pagefile)
continues to allocate the lowest valid free identifier. The metadata data
argument is its validated bitmap, generation and count. The private allocator
also owns two 64-bit words. Each summary bit covers a group of up to 64 bitmap
bytes and records whether the group contains at least one free identifier.
Unused page bits and groups contribute no free identifier. With 65,536 pages
there are at most 8,192 bitmap bytes and 128 groups. The group summary is derived
in memory and is never serialized.

| State and event | Guard, action and outcome |
| --- | --- |
| Opening, new file | Build the empty bitmap and its summary before writing the two original metadata slots. No page operation is enabled before the existing open sequence completes. |
| Opening, existing file | Retain geometry, checksum, selected-generation and allocated-extent admission. Build the summary from the selected, admitted map. Existing metadata bytes remain unchanged. |
| Ready, allocate | Apply the health, capacity and generation guards in order. Select the lowest marked group, the first free byte in it and that byte's lowest valid free bit. Prepare one bitmap-byte change, next count, next generation and the exact encoded metadata slot. Write and synchronize the zeroed record, then publish the metadata copies in their existing order. |
| Ready, deallocate | Apply the health, membership and generation guards in order. Prepare a single bitmap-byte change, next count, next generation and the exact encoded slot. Publish both metadata copies in their existing order. |
| Publishing, success | After both synchronized copies succeed, adopt the byte, count and generation and recompute only the affected group's bit. This step does not allocate or call I/O. |
| Writing or publishing, I/O failure | Follow the existing poison transition and keep the last acknowledged bitmap and its summary in memory. Reopen chooses and validates the durable copies using the original rules. |

Within `Ready`, each summary bit equals the presence of a valid free bit in its
group, and `allocated = popcount(bitmap)`. Allocation considers at most two
summary words and 64 consecutive bitmap bytes, using one exact bit selection
in the chosen byte. Updating a group visits at most 64 bytes. Thus both
selection and summary maintenance are constant work under the admitted
geometry and independent of the number and placement of allocated pages.
Summary construction examines at most the admitted bitmap extent once.

Mutation prepares the canonical slot by copying the bitmap directly to
that slot and applying the staged byte change there before CRC32C. It does
not clone the owning bitmap. The encoded extent and the two synchronized
slot writes remain required. If `B` is the bitmap extent and `M` the
16 KiB slot extent, encoding still copies `B` bytes and checksums `M`
bytes. Allocation additionally writes and checksums one admitted payload.
A shared immutable zero payload of the maximum admitted page size supplies
the exact prefix of each required size.

Refinement checks must cross byte, group and summary-word boundaries, verify
full and partially used final groups, reopen with a high allocated page and
sparse holes, and compare the selected identifiers, initialized payloads and
encoded metadata to the prior path. Verify that a failed read or publication
cannot release or expose a different bitmap version. Native timing must
distinguish algorithmic selection and preparation from synchronized file
operations whose latency is determined by the platform.
