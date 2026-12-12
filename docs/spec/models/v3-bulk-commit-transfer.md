# Bounded V3 live commit transfers

- Status [I] implemented and locally exercised.
- Requirement GFS-STORAGE-001.
- Decision [ADR 0049](../../adr/0049-v3-bulk-commit-transfer.md).
- Composition [V3 wire](../storage-v3.md) and [V3 file](v3-file-foundation.md).
- Evidence [native V3 storage comparison](../../../engineering/evidence/native-v3-storage-gaps-local-2026-12-12/README.md).

The logical operation appends the identical ordered redo records, then
installs the identical after-images at their admitted addresses. Frame
identity, checksum inputs, zero padding, synchronization and both anchor
transitions have one ordering. No new file role or format enters the
transition. The live caller lends immutable complete page images for the
entire synchronous commit and serializes access to the locked file pair.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Healthy, admitted base and target | Check ordered images, each page envelope, complete tail, credit transitions and immediate roots before arming. | Same first admission error and no writes on rejection. |
| Armed, live owner | Construct at most eight canonical frame prefixes. Borrow the corresponding immutable pages, settle the ordered checksum over prefix and page in logical order, and transfer their byte concatenation. | Same WAL prefix at a given cut byte. Further failure returns indeterminate. |
| Armed, every redo byte written | Write the same footer and synchronize the WAL. | A fully admitted redo can recover the same target. |
| WAL durable, live plan retained | Send the same checked images directly to their admitted addresses. Coalesce only adjacent physical IDs within a bounded chunk. | Main writes follow the original ID order. Any prefix failure is indeterminate. |
| Complete WAL on reopen | Validate the actual logged bytes and apply via the ordinary checked redo reader. | Preserve original recovery admission and diagnostic order. |
| Main data installed | Write and synchronize each target anchor, then retire the WAL. | Same publication and poison behavior as the existing owner. |

Splitting the frame into prefix and page changes no byte. With initial
checksum state fixed, updating over the prefix then page gives the CRC
of their concatenation. The ordered footer sees the nonzero frame CRC
in the prefix. The base append limit and admitted reserved credit list
determine a unique ID for every frame ordinal. Consecutive main slices
must have consecutive IDs, so a transfer cannot cover any unlisted
credit, live page or uninvolved gap. Both transfers are synchronous
within immutable borrows. No whole frame or page is copied into a
second lifetime owner.

For F frames of B bytes and transport window W, checking and sealing
cost O(FB), bounded by the bytes that must reach both files. The live
strategy uses O(W) scratch for prefixes and span descriptors, with
no extra after-image retention. Native faults and partial transports
permit prefix progress. The happy path issues ceil(F/8) WAL calls for
frames and sum(ceil(run_length/W)) main transfers for contiguous runs,
apart from fixed publication and synchronization steps. Recovery retains
its ordinary bounded buffers and reads the actual redo content.

Verify independent exact WAL and main byte oracles, partial writes beyond
the first frame within a group, group boundaries, reserved gaps, and
recovery to the same old or target state. Compare paired native Release
commit and whole-process RSS against the actual prior source.
