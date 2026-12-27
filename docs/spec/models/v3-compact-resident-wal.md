# Compact resident V3 redo stream

This refinement of [bounded commit transfers](v3-bulk-commit-transfer.md)
and [alternating durable anchors](v3-alternating-durable-anchors.md) applies
the established lossless page-packing rule to a small immutable resident
redo plan. It retains the full logical PageImage and complete redo
checksum; only the physical zero suffix is excluded. Unlike the rejected
[ADR 0073](../../adr/0073-v3-sparse-canonical-wal.md) trial, the stored
stream is consecutive and its logical file length also decreases.

## Representation and admission

The logical frame is the existing 24-byte prefix followed by an exact
16 KiB checked page image. The envelope's 64-byte header contains the
checked little-endian payload length L. Its complete payload is followed
by exactly zero bytes through the end of the page. Define stored frame
length S = 24 + 64 + L. Reconstruction concatenates the stored bytes
with exactly 16,384 − 64 − L zero bytes. For every admitted page these
operations are inverse, with the original page CRC, full logical frame
CRC and frame identity unchanged.

A WAL header with byte 110 zero retains its existing 128-byte wire
format and fixed frame width. Bytes 111–127 are zero. With byte 110
one, byte 111 and bytes 120–127 are zero and bytes 112–119 contain the
little-endian sum of the stored frame lengths. The header CRC covers
the entire header. The compact form is admitted only for an alternating
target, between two and 32 ordered frames and a total saving of at least
one full page. Its stored frame extent is checked against F × 88 and
F × 16,408 − 16,384. The existing logical full-frame WAL quota still
applies before the optimization and at reopen. The complete compact
file length is 128 + sum(S) + 32. The footer has its existing generation,
frame count and CRC over the compact header followed by the **full
reconstructed logical frames** in order. The format does not derive
layout or size from a native object representation.

The logical pre-arm validation of every page, ordered destination, frame
count, full extent, allocation transition, target boundary and eventual
epoch remains the ordinary path. Only an immutable complete resident
owner already checked by that path may select compact framing. The
writer calculates each S from the checked actual header and retains
at most 33 bounded offsets including the end. Any ineligible shape
retains ordinary full framing. The native transfer borrows each exact
prefix and used page prefix in the existing bounded scatter groups. No
new page image or expanded row payload is copied. The writer emits the
checked header, all compact frames and existing footer consecutively;
requests the existing full WAL synchronization; installs the immutable
full after-images and target parity anchor; then retires and synchronizes
WAL before publishing. The three armed barriers remain unchanged.

## Recovery and failure outcomes

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Healthy, checked immutable resident plan | Derive the bounded stored offsets after ordinary admission; select the compact mode only when the exact saving reaches its threshold. | Same successor or ordinary pre-arm rejection, with unchanged logical quota. |
| Armed, emitting a compact archive | Write complete header followed by ordered stored frame prefixes and exact used page bytes, then footer. | A short transfer leaves a prefix of this canonical stored stream; no home install can occur before WAL synchronization. Any returned failure is indeterminate. |
| Opening, compact header admitted | Check the full logical quota, stored extent and existing anchor mode. A shorter stream is incomplete. An exact-length stream must contain every frame and its footer. An overlong stream rejects. | No replay authority before complete checked admission. |
| Complete stored stream, next frame | Before reading a payload, check remaining extent for the entire 24 + 64 prefix and read it. Derive and bound L against the page payload cap and the remaining stored extent. Read precisely L bytes, fill the omitted suffix with zeros in one bounded full-frame owner and run the existing exact frame decoder. | The same full logical page or a reached malformed-frame or native transfer failure. Preserve actual frame offsets only after successful inspection. |
| Last frame reached | Require the exact declared stored extent and ordinary ordered destination and root coverage checks. Verify the existing footer over the compact header and reconstructed full logical sequence. | A sealed complete recovery owner or a rejection without main mutation. |
| Complete redo, root and allocation authority checked | Use exact admitted frame offsets to reconstruct and verify each reached frame within its stored span for overlay and installation. The existing ordered replay and dual-anchor repair rules apply to full after-images. | Identical recovered target, including canonical main page padding. A later failed read/validation leaves only the preceding installed ordered prefix and retains redo authority. |

A complete compact archive with malformed lengths, unknown mode, incorrect
reserved bytes, inconsistent stored extent, corrupted header/footer, missing
coverage, mismatched image bytes or unauthorized destinations rejects before
recovery writes. The existing incomplete-WAL and stable adjacent anchor
rules apply to its admitted header. The older checked reader rejects a
nonempty new-format archive at header admission. Main bytes, page roles,
anchors and the empty retired sidecar retain their original format.

For F admitted frames with page size P, the ordinary lower bound for
checking full logical images is O(F·P). The selection adds O(F) reads of
already checked fixed headers and O(1) bounded scratch (33 offsets).
On the admitted writer the WAL transfer volume is the exact sum of used
bytes plus fixed prefix/header/footer, whereas main transfer stays F·P.
Compact recovery inspects, lends and installs complete reconstructed
frames in F ordered bounded operations, O(F·P) computation, at most
one full-frame scratch and 33 offsets. Live resident plans retain no
additional full pages. The ordinary full-frame path is unchanged for
borrowed staged, split, spilled, dense, short and unsupported inputs. Recovery validates both
stored geometry and logical CRC; this is a lossless transport refinement
and retains the original durable ordering and authority.

Verify independent wire bytes and checksum reconstruction, both header
modes, exact frame boundaries and length corruption, empty/incomplete and
complete redo, torn footer and home/anchor writes, bounded fallback and
WAL quota, stale alternate peers and retries. Compare process-attributed
writes, small writer latency, large staged controls, RSS and native oracle
results against the actual preceding source before adopting the default.
Physical power-loss and device-level qualification remain open.

## Consuming a complete resident staging tail [I]

Before arming physical redo, a staged publication that transfers ownership can
use the same checked framing as an immutable vector. Require the complete
sequence from ordinal zero in one immutable resident window and the existing
two to 32 frame and savings checks. A split prefix, spilled frames, a short
borrow or a declined savings check preserves full framing. The const staged
overload keeps its ordinary transport. Selection changes neither durable
encoding rules nor read authority.

Borrow only to derive offsets after admission. The span expires before the
first write. WAL emission reborrows the same frozen windows in order under
exclusive ownership. Only after the footer and any required alignment bytes
have reached the kernel can the consumer discard its staging. Home replay
then reconstructs each checked image from synchronized WAL, never from that
expired borrow. Rejection, poisoning, WAL retirement and root selection
retain their original boundaries. Existing quota, CRC, allocation, byte
extent, prefix and address checks apply in full. Preflight uses O(F) time
on F headers with O(1) bounded storage, no additional I/O or page buffer.
Reconstruction still costs O(F × page size) and may use more replay calls.

Compare both owners to the independent compact byte oracle before WAL sync,
inside the footer, on the second home image and while installing the anchor.
Verify predecessor or successor under two independent opens. A const scratch
fixture must retain the full redo byte oracle.
