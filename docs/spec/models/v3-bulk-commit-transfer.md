# Bounded V3 commit transfers

- Status [I] implemented and locally exercised.
- Requirement GFS-STORAGE-001.
- Decision [ADR 0049](../../adr/0049-v3-bulk-commit-transfer.md).
- Composition [V3 wire](../storage-v3.md) and [V3 file](v3-file-foundation.md).
- Evidence [native V3 storage comparison](../../../engineering/evidence/native-v3-storage-gaps-local-2026-12-12/README.md)
  and [native staged WAL apply](../../../engineering/evidence/native-v3-wal-apply-2026-12-15/README.md).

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
| WAL durable, scratch-backed plan or admitted recovery | Read the actual WAL in windows of at most four frames. Within a successful read, check each frame and its exact admitted physical destination before adding its after-image to a contiguous run. Flush that run before borrowing the next window or starting a run across a gap. | Identical after-images in physical ID order. A singleton uses the ordinary write. |
| Redo window read fails | Read, check and apply each frame in that window in order. If each succeeds, report the original window read failure. | Same first failure and installed prefix as ordinary redo. |
| Later frame check fails after an admitted prefix | Settle the prior prefix before reporting the check failure. This includes an allocation failure while constructing a later diagnostic. | An earlier transfer failure wins and further work stops. The ordinary post-arm outcome and recovery authority apply. |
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

## Reuse the checked frame checksum

The reference footer recurrence is a CRC32C over the canonical header
and complete stored frames. Write `Z(n, x)` for the linear operation
that advances the raw reflected CRC state `x` over `n` zero bytes.
Z composes by adding byte lengths and distributes over XOR. For two
byte strings A and B the finalized update is
`crc(A || B) = Z(|B|, crc(A)) XOR crc(B)`. The initialization and final
complements are already included in the two finalized inputs.

Let F be the exact frame length and M the fixed offset of its CRC field.
Let C be the calculated CRC with the four CRC bytes treated as zero.
Writing C in little endian contributes `Z(F - M, C)` to the stored
frame CRC. The first four of these bytes account for feeding the
little-endian word into the reflected recurrence from zero. The
remaining bytes advance the difference over the unchanged suffix.
Thus each ordered step takes the prior finalized checksum P to
`Z(F, P) XOR C XOR Z(F - M, C)`. Compute the two fixed shifts once
as read-only linear lookup tables generated from the canonical byte
recurrence. This preserves the ordinary full-byte oracle even for
arbitrary prefix and page contents.

The live writer advances the footer only after computing C from the
actual frame bytes it is about to write. Complete WAL inspection
advances the footer only after the actual stored frame passes its
original CRC, page and admission checks. Installed pages still follow
the original replay checks. Frame order, admission and first-failure
behavior remain those of the complete-byte reference.

## Reuse the current frame verification for its embedded page

Let B be the fixed page length, M the byte offset of the page's
checksum, C the stored page CRC, and P the CRC of the frame prefix
with its frame checksum treated as zero. Let F be the stored frame
CRC, after it has been checked against the actual frame bytes with
the frame checksum treated as zero. The same concatenation law
establishes that the finalized CRC of the complete embedded page
is `F XOR Z(B, P)`. Its ordinary page checksum passes exactly when
that value equals `C XOR Z(B - M, C)`.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| A frame of the exact admitted extent | Check the reserved prefix and the ordinary frame CRC over the actual bytes. | The ordinary prefix or frame checksum diagnostic wins on failure. |
| Frame CRC verified | Borrow its page from the same immutable byte span. Check the ordinary page magic, header, role, payload extent and zero padding. Validate the page checksum using the two fixed shifts and the checked frame CRC. | Identical decoded page header or original page diagnostic. |
| Validated page | Check the frame reference and admitted target. | The identical page proceeds to the ordinary replay checks and ordered installation. |
| Ordinary page read | Select the same page decoder with its complete-byte checksum check. | An independent page check retains its existing input authority and results. |

This refinement applies to each reached frame in live staged installation,
WAL inspection and recovery. No checksum from an earlier read or from
another owner substitutes for a current frame verification. Even a frame
with a recomputed frame CRC and a wrong embedded page checksum must
produce the ordinary page diagnostic. The checks for role, bounds and
padding remain part of the common page decoder. The two fixed shifts
add 1 KiB of read-only lookup tables. Verification still reads the
complete frame once and retains O(1) checksum state per invocation.
Compare independently resealed frames containing corrupt pages and
competing frame and page errors with the complete-byte oracle. Positive
cases include empty, partial and full payloads and arbitrary stored
reference coordinates. Measure the staged commit and recovery boundaries
separately, with the resident installation serving as a control.

For F frames of B bytes and transport window W, checking and sealing
cost O(FB), bounded by the bytes that must reach both files. The live
strategy uses O(W) scratch for prefixes and span descriptors, with
no extra after-image retention. Native faults and partial transports
permit prefix progress. The happy path issues ceil(F/8) WAL calls for
frames and sum(ceil(run_length/W)) main transfers for contiguous runs,
apart from fixed publication and synchronization steps. Recovery keeps
its bounded four-frame buffer and reads the actual redo content. The
same reader serves scratch-backed installation and recovery. It consumes
ceil(F/4) input transfers on a complete no-retry read, or bounded scalar
fallback for a failed window. Successful redo main transfers equal the
number of consecutive-ID runs within the read windows, between ceil(F/4)
and F. No transfer includes the frame prefix or an omitted page. The
writer adds four span descriptors and borrows images only until the
synchronous group completes. It performs O(FB) validation and transfer
work with no extra image copies. A failure reports bounded prefix
progress and makes no additional attempt to install anchors or retire
WAL. The same vector path serves the deterministic native VFS faults.
Each footer step adds constant arithmetic and reads no frame payload.
The fixed shift tables occupy 1 KiB across both shifts and do not grow
with page count, input skew or participants.

Verify independent exact WAL and main byte oracles, partial writes beyond
the first frame within a group, group boundaries, reserved gaps, and
recovery to the same old or target state. Compare the checked prefix
when a later destination is invalid and when that prefix itself fails.
Compare paired native Release commit and whole-process RSS against the
actual prior source. Distinguish the already-windowed resident route,
scratch-backed publication and file-backed SQL preparation.
