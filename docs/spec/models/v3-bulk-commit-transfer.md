# Bounded V3 commit transfers

- Status [I] implemented and locally exercised.
- Requirement GFS-STORAGE-001.
- Decision [ADR 0049](../../adr/0049-v3-bulk-commit-transfer.md).
- Composition [V3 wire](../storage-v3.md) and [V3 file](v3-file-foundation.md).
- Evidence [native V3 storage comparison](../../../engineering/evidence/native-v3-storage-gaps-local-2026-12-12/README.md)
  and [native staged WAL apply](../../../engineering/evidence/native-v3-wal-apply-2026-12-15/README.md).

The logical operation appends the identical ordered redo records, then
installs the identical after-images at their admitted addresses. Frame
identity, checksum inputs, zero padding and synchronization retain their
ordering within the admitted publication mode. This transfer strategy
composes with the [mirrored and alternating anchor protocol](v3-alternating-durable-anchors.md).
The [compact resident redo](v3-compact-resident-wal.md) mode also preserves
the complete logical sequence while reducing the consecutive stored length.
The live caller lends immutable complete page images for the entire
synchronous commit and serializes access to the locked file pair.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Healthy, admitted base and target | Check ordered images, each page envelope, complete tail, credit transitions and immediate roots before arming. | Same first admission error and no writes on rejection. |
| Armed, live owner | Construct canonical frame prefixes for the selected bounded window. Borrow the corresponding immutable pages, settle the ordered checksum over prefix and page in logical order, and transfer their byte concatenation. | Same WAL prefix at a given cut byte. Further failure returns indeterminate. |
| Armed, every redo byte written | Write the same footer and synchronize the WAL. | A fully admitted redo can recover the same target. |
| WAL durable, live plan retained | Send the same checked images directly to their admitted addresses. Coalesce only adjacent physical IDs within a bounded chunk. | Main writes follow the original ID order. Any prefix failure is indeterminate. |
| WAL durable, scratch-backed plan or admitted recovery | Read the actual WAL in the selected bounded windows. Within a successful read, check each frame and its exact admitted physical destination before adding its after-image to a contiguous run. Flush that run before borrowing the next window or starting a run across a gap. | Identical after-images in physical ID order. A singleton uses the ordinary write. |
| Redo window read fails | Read, check and apply each frame in that window in order. If each succeeds, report the original window read failure. | Same first failure and installed prefix as ordinary redo. |
| Later frame check fails after an admitted prefix | Settle the prior prefix before reporting the check failure. This includes an allocation failure while constructing a later diagnostic. | An earlier transfer failure wins and further work stops. The ordinary post-arm outcome and recovery authority apply. |
| Main data installed | Live installation writes and synchronizes the target parity anchor. Mirrored mode also synchronizes the second target anchor. Alternating mode retains the exact base anchor. Complete redo recovery synchronizes each target anchor in its guarded repair order. Retire and synchronize the WAL. | Same mode-specific publication and poison behavior as the existing owner. |

## Contiguous resident installation

The admitted immutable resident span owns exactly one complete page per
frame, in ordinal order. Start at its first pending ordinal and admit the
same checked physical offset as before. Take at most 17 remaining images.
If the run starts in the reused prefix, stop at the first nonconsecutive
destination or the window end, including any consecutive transition into
the new tail. Otherwise the checked tail rule fixes every remaining ID as
the base high water plus one plus its ordinal within the tail. The entire
window is then consecutive. Empty input issues no transfer.

Borrow the byte view of the selected contiguous subspan through one
synchronous native write. The page size equals the image object size and
the image is an array of bytes. The view is exactly the previous ordered
concatenation, bounded by 17 times 16 KiB, under the same admitted file
extent. Native ownership and range checks precede the transfer. Short
progress advances the byte suffix; interruption retries and zero progress
or a reached failure stops the run. Only success advances the ordinal.
The same byte cut exposes the same installed prefix, with unchanged redo
authority, post-arm indeterminacy and anchor barriers. Staged installation
and recovery still validate the actual WAL.

For F frames with R reused destinations, the admitted plan needs at most
O(R + ceil((F − R)/17)) destination probes and constant auxiliary space.
At most one prefix window can extend into the tail. The exact ordered
windows and their count are preserved, including isolated or fragmented
credits. There is no per-page slice array for home installation. The
transfer still sends F full pages, including every zero byte. Exercise
the first and second window with partial native transfers and compare
the interrupted pair and the reopened target to independent bytes.

## Larger staged transport window

The scratch-backed caller admits the larger transfer strategy only with at
least 256 complete staged pages and an available private buffer for at most
32 WAL frames. Allocation is optional before arm; exhaustion selects the
ordinary eight-page writer and four-frame WAL replay. The large buffer owns
33 whole-page storage slots and lends at most 32 pages to the staged image
reader. After those synchronous reads and WAL writes finish it lends its byte
extent to the actual WAL frame reader during installation. These stages do
not overlap. No previously validated image is substituted for a current WAL
read, and the CRC, full page checks, reserved fields, destination checks,
order and synchronization all remain the common operations.

| Large strategy state | Transition and outcome |
| --- | --- |
| A large pre-arm read fails | Revisit its admitted extent through the ordinary eight-page reads and their ordered exact fallback. Return the first prior-path read or validation failure; if they succeed, retain the original large-read failure. |
| A large post-arm staging read fails | Read and write the corresponding ordinary eight-page subwindows in order. A prior reached I/O failure wins. If every subwindow succeeds, retain the original large-read failure without a footer. |
| Actual large WAL read fails | Visit and settle the corresponding ordinary four-frame subwindows in their order, including their ordinary scalar fallback and prefix flushing. Return the first reached failure or, if all succeed, the original large-read failure. |
| Complete large window read succeeds | Validate or encode every reached frame in ordinary order; apply only its verified consecutive physical destinations. The existing diagnostic-prefix flush applies inside the larger window. |

Only the selected live scratch-backed plan uses these larger windows;
resident installation, ordinary short staging and recovery retain their
prior widths. For `F` admitted pages the healthy large path takes
`ceil(F/32)` stage reads in each phase and at most that many contiguous
WAL prefix-and-image transfers. Installation borrows at most 32 frames per
read and writes their verified consecutive runs. A terminal failed large
read can add at most 32 ordinary image or frame reads and the bounded
previous subwindow attempts. The optional transfer buffer occupies 33
whole pages irrespective of `F`; its memory is shared between the two
transport phases, and no new retained per-frame metadata is introduced.
The same fixed-count vector adapter admits at most 64 nonempty slices,
within the native vector limit. A byte cut in any slice preserves precisely
the corresponding canonical WAL or main-file prefix. Verify complete
native bytes, cross-window and partial-vector failures, competing recovery
diagnostics and peak memory against the prior source.

Splitting the frame into prefix and page changes no byte. With initial
checksum state fixed, updating over the prefix then page gives the CRC
of their concatenation. The ordered footer sees the nonzero frame CRC
in the prefix. The base append limit and admitted reserved credit list
determine a unique ID for every frame ordinal. Consecutive main slices
must have consecutive IDs, so a transfer cannot cover any unlisted
credit, live page or uninvolved gap. Both transfers are synchronous
within immutable borrows. No whole frame or page is copied into a
second lifetime owner.

## Large contiguous COW transfers

The [COW intent](v3-cow-intent.md) consumes a contiguous fresh suffix
twice. The first traversal settles page checks and the ordered marker
digest before arming. After synchronizing the marker, the second traversal
checks all reached images again, then writes each checked contiguous window.
The marker and anchor sequence, replay authority, WAL limits, local owner
and first failing phase remain those of the ordinary COW profile.

| State and guard | Action | Outcome |
| --- | --- | --- |
| At least 4096 staged frames, eligible COW threshold, alternating target at the end of an entirely fresh tail | Try one private 64-page transport buffer before arm. If unavailable, attempt the established 33-page allocation and then ordinary embedded scratch. | Fixed owner for both phases, chosen before any source borrow. |
| Wide preflight or checked direct transport | Request at most 64 contiguous images, consume in ordinal order and end the borrow before the next request. | The directory and terminal roles, byte digests, exact home offsets and payloads are unchanged. |
| A later role or credit guard declines direct COW | Limit WAL framing and replay to the existing 32-frame and 64-slice bounds independently of scratch capacity. | Original redo framing and installation authority. |
| A wide private transfer read fails | Settle the prior 32-page windows, including 8-page and scalar fault handling. Report the first reached failure or the original wide failure when all smaller requests succeed. | Bounded descent with the original pre-arm rejection or armed indeterminate outcome. |
| Failure during a contiguous home write | Stop at the native error. Keep the synchronized marker and ordinary poisoned owner. | Reopen using the checked provisional content boundary, preserving rollback or roll-forward. |

For F images the two healthy phases each borrow at most ceil(F/64)
windows. Each full wide window occupies 64 times 16 KiB, a constant
one MiB. The optional region replaces the ordinary large transfer
owner. Its leading 32 full WAL frames fit with their prefixes. Only a
bounded suffix of at most 64 images can be reached by diagnostic replay
after a failed wide read. No file offset or vector count grows with
scratch ownership. All byte counts remain bounded by the original
admitted extents. Verify at the exact automatic threshold using native
transfer counts, unchanged durable barriers, reopened boundary images,
scratch allocation fallback and a byte cut beyond frame 32.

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

The live writer advances the footer only after computing C for the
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

## Encode the frame of a validated resident image

A successful pre-arm page admission validates its stored CRC `C` on
the exact resident image. The synchronous commit lends that immutable
owner until installation completes. A private staging-tail window can
also borrow its complete initialized resident pages from their original
owner. For either strategy, with `P` page bytes and the CRC field at
offset `M`, the full stored-page CRC is
`C XOR Z(P - M, C)`. For the newly assembled zero-checksum frame prefix
`A`, its canonical frame CRC is therefore
`Z(P, crc(A)) XOR C XOR Z(P - M, C)`.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Frame encoding follows successful pre-arm admission and borrows the same immutable resident image | Form the canonical prefix with a zero frame CRC. Compute the concatenation using the checked page CRC and the existing fixed shifts. | Exact ordinary frame CRC and prefix bytes, with no additional payload scan. |
| Encoding reads a scratch-backed disk window, including a mixed disk and resident window | Compute the ordinary CRC over the newly reached image bytes. | Current physical bytes retain their independent checksum authority. |
| Current WAL decode | Verify its complete actual frame before decoding the embedded page and applying the admitted destination. | Unchanged first error, installation and recovery. |

Standalone frame encoding checks its actual borrowed page before the
resident calculation. No external page
descriptor or previous disk read authorizes a checksum substitution.
The refinement adds constant computation and no retained frame metadata
or I/O. It avoids one `O(P)` CRC pass for each qualified resident image.
For the large staged strategy only its bounded resident tail and a
wholly resident prefix window can use this proof. Disk window reads
and their ordinary fallback remain independent. Compare the derived and
full-frame prefixes and independent golden bytes for all payload extents,
and exercise invalid input through the ordinary checked encoder.

For F frames of B bytes and transport window W, checking and sealing
cost O(FB), bounded by the bytes that must reach both files. The live
strategy uses O(W) scratch for prefixes and span descriptors, with
no extra after-image retention. Native faults and partial transports
permit prefix progress. The ordinary happy path issues ceil(F/8) WAL calls for
frames and sum(ceil(run_length/W)) main transfers for contiguous runs,
apart from fixed publication and synchronization steps. Recovery keeps
its bounded four-frame buffer and reads the actual redo content. The
same reader serves ordinary scratch-backed installation and recovery. It consumes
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
