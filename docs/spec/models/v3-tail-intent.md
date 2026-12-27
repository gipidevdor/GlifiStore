# Large V3 tail-only commit intent [I]

Optional implementation-derived refinement of GFS-STORAGE-001, GFS-TX-001 and
GFS-FINAL-PAGED-HTAP-001. Composition
[alternating durable anchors](v3-alternating-durable-anchors.md),
[bounded commit transfers](v3-bulk-commit-transfer.md),
[retained redo prefix](v3-retained-redo-prefix.md) and
[durable read overlap](v3-durable-read-overlap.md).
The wire and recovery paths are implemented in
`src/storage/paged/wire.cpp`, `replay.cpp` and `file.cpp`.
The fresh-root selection is implemented in the catalog writer's final
preparation. Targeted isolated native Release wire, storage and fault
tests pass on these exact protocol and fixture sources. The public
profile remains opt-in pending integrated qualification and comparative
measurements.

A large immutable fresh tail already has a stable physical destination.
An intent records its exact boundaries and ordered checksum instead of
writing a second copy of every image. A complete prepared intent has provisional-tail authority only.
A separate commit seal authorizes publication. Its seal can
only be written after successful full synchronization of all fresh data.
The ordinary WAL still contains complete after-images and its complete
record still authorizes roll-forward.

## Admission and immutable authority

Under the existing exclusive writer authority, let B be the actual
published base Anchor/RootSet and T its exact next alternating Anchor.
Let F = T.high_water − B.high_water be positive. The optional public dispatch profile starts at 4,096 frames (64 MiB of full page
images). The checked wire admits a positive exact fresh-tail count independently
of dispatch thresholds. The internal owner can admit a smaller threshold
for fault and equivalence witnesses. Require exact one-to-one ordered frames for addresses
B.high_water+1 through T.high_water, target RootSet at T.high_water, and
no other RootSet or Reserve frame. The actual base and target have empty
Reserve credit sets and no reusable/retirement ledgers. Every previous
address is untouched. Check the original full-image WAL quota even though
the physical intent is much smaller. Check all file extents, frame counts,
canonical page/descriptor bytes, identity, birth, target catalog boundary,
predecessor witness, target epoch retention and ordinary diagnostic order.
Verify actual stable base anchor pair, base boundary and exact main extent
under the native owner before arm. A reached contradictory base or I/O
failure rejects before modification. The serialized owner also settles
any retained-prefix retirement and pending empty-WAL synchronization before
reusing the sidecar. No intent appends behind a retained prefix.

CatalogWriter keeps its existing potential RootSet reuse throughout normal
planning and earlier capacity checks. At finish, after all preceding
destinations are assigned, it may prefer a fresh final RootSet only when
the opt-in profile, exact final frame-count threshold, empty credit set and
checked next() capacity all hold. If there is no fresh root allowance, use
ordinary reuse and complete redo. A failed private append still has the
ordinary definite preparation outcome. The optional profile can consume
one extra 16 KiB main page per eligible bulk publication; no occupied
addresses or allocation limits are relaxed. Raw commits outside the exact
admitted shape retain ordinary complete redo.

## Wire records and transfer

V3 header byte 111 value 2 denotes the single fresh-tail intent.
Values 0 and 1 retain ordinary and bounded retained redo respectively.
Value 3 selects the distinct [metadata-only COW intent](v3-cow-intent.md)
with its own joint home synchronization and provisional recovery authority.
Compact framing and reserved bytes are zero for an intent. The 128-byte
header binds B, T and F. An existing 32-byte footer encodes the generation,
frame count and ordered CRC32C of the header followed by the **virtual
canonical complete WAL frames**, including their full after-images. Footer
CRC protects the intent metadata; its ordered image checksum is checked
against the actual tail before seal or recovery publication. The prepared
metadata occupies exactly 160 bytes. Extend the prepared record to the next
16 KiB boundary using native zero extension before its full synchronization.
The later seal starts on the next aligned page, preserving the previously
synchronized intent page. Check all reached padding bytes for zero.

Append one 48-byte commit seal with a distinct GLIFCOM3 magic,
little-endian generation, frame count, target high-water, ordered image
CRC32C, CRC32C of the exact 160 prepared bytes, seal CRC32C (zeroed for its
calculation), and reserved zero u32. A complete sealed intent is exactly
16 KiB + 48 bytes. A reached short seal must match the prefix of the expected
canonical seal. Unknown discriminants, inappropriate modes, malformed
complete metadata and excess bytes reject. Older V3 decoders reject the
nonempty new mode. Main-file page and anchor encodings are unchanged.

Use the existing checked page and frame checksum composition for the
ordered image digest. It may be accumulated during pre-arm page validation
using the checked envelope CRC. The transfer borrows immutable resident
images or bounded windows from the exclusive unlinked staged owner. For
staged reads, validate the actual reached image, qualified ordinal and
checksum again as it is transferred. Recompute the ordered digest over the
actual images lent to main in order and compare with the prepared digest
before data synchronization or seal. The resident transfer validates its reached pages through the same bounded
operator. A failure leaves a checked or torn provisional write prefix. No new retained per-page index, allocation authority or native worker
is required. Old-root readers may overlap fresh-tail transfer under the
existing read gate. Every visible reference is below the unchanged base
extent and no reader can acquire the private target.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Healthy, all ordinary and intent-specific checks succeed | Write the complete prepared intent at byte zero, extend its canonical zero padding, then fully synchronize WAL. | An armed I/O failure returns indeterminate. Main remains unchanged until this sync succeeds. |
| Prepared intent synchronized | Transfer the exact admitted fresh tail. Recheck actual ordered image digest and full-synchronize main data. | All previous addresses/anchors unchanged; fresh tail remains provisional. An armed failure returns indeterminate. |
| Complete fresh data synchronized | Append the exact commit seal and fully synchronize WAL. | Complete seal is redo authority even if the native sync's acknowledgement is cut, since complete data sync preceded the first seal byte. |
| Complete seal synchronized | Write only T's parity anchor and fully synchronize main. | One durable main generation. The exact B anchor in the other slot or surviving mirrored base remains intact. |
| Target anchor synchronized | Truncate WAL to zero and fully synchronize WAL retirement. Adopt T and publish the prepared epoch. | Original acknowledged-home-installation boundary. An armed failure before publication returns indeterminate. |
| Earlier reader during transport | Resolve only its exact retained main references and release ownership before page reuse. | Same old generation, never a partial new tail. |

The five full synchronization requests in this initial profile are
deliberate. They protect the exact rollback authority before extension,
the complete data before a commit seal, the seal before anchor mutation,
and the anchor before WAL reuse. A later deferred-anchor profile might
acknowledge immediately after the seal synchronization with home data
already readable, but would need a separate pending-anchor/retirement
owner and checkpoint model before the next commit can reuse the sidecar
or the old anchor root. A large synchronous final checkpoint is the
comparison boundary here. The optional [installed-record retirement](v3-installed-redo-retirement.md)
profile introduced by [ADR 0097](../../adr/0097-v3-installed-redo-retirement.md)
retains all preparation, seal and anchor barriers, then acknowledges the
synchronized target before retirement. The immediate-checkpoint comparison
still includes all five barriers.

## Recovery, exact authority and fault cuts

Before any recovery mutation admit the header, extent and quota with
checked arithmetic; distinguish this mode from normal complete redo.
For a first short/partial intent, retain ordinary incomplete-record rules.
A complete metadata footer with a short canonical padding prefix also has
no home-transfer authority. The actual stable anchors, base boundary and
main extent must still be exact until the prepared aligned extent is complete.
A complete aligned intent without a complete seal can coexist with a provisional physical extent between
the exact base and target lengths inclusive.

**No seal or an exact short seal.** The actual main anchor pair must
still be its original stable base pair: either equal exact B copies, or
the exact qualified adjacent predecessor and B at its correct parity.
Read and check the actual B RootSet/catalog boundary and predecessor,
the empty credit/ledger set and the exact physical extent bounds. The
provisional tail has no publication authority, even when fully transferred.
Do not infer a committed target from a complete tail, and do not read
uncommitted partial pages as committed content. A valid target anchor,
torn base/peer, unrelated anchor, invalid prepared metadata, malformed
short seal, extent below B or beyond T, or corrupt checked base rejects
before mutation. Under checked base authority truncate only the provisional
tail to B's exact extent, synchronize main, then truncate and synchronize
the WAL. Interrupted cleanup retains the intent and the same base proof
until the base length is synchronized; a subsequent clean empty WAL has
the exact durable base. An indeterminate caller may observe rollback.

**Complete, exact commit seal.** The actual main extent must equal T's
exact extent. Qualify the surviving anchors with the same exact base/
target or checked stale-peer rules as ordinary complete redo; no unrelated
valid peer or missing exact binding can authorize repair. The actual
B RootSet, catalog boundary and predecessor are still untouched. Inspect
every fresh page in physical order, validate its qualified reference,
identity, canonical page bytes, admitted role and ordered checksum.
Require exactly one target RootSet at its specified final destination,
the exact target catalog boundary, exact predecessor B and unchanged
empty credit/ledger set. Compare the full ordered digest to the sealed
intent. A missing, truncated or malformed fresh page, extent mismatch,
noncanonical seal, contradictory root, changed allocation or digest mismatch
is corruption and preserves both files. It cannot be treated as rollback.
Sync the checked complete intent and its binding and the actual complete
main data before any repair. Install and fully synchronize the two target
anchor copies in the ordinary recovery order preserving an exact surviving
binding across interruption; retire and synchronize WAL only afterward.
No tail page needs to be rewritten. Interrupted repair has the same sealed
roll-forward authority. An ordinary complete after-image WAL continues its
original recovery and never takes the intent rollback path.

The native exclusive-owner and reliable ordered full synchronization
assumptions are the same as ordinary V3. CRCs, qualified coordinates,
bounds and structural checks establish corruption detection within that
model. Authentication against an external actor that forges coherent
records and data is outside the profile. A post-acknowledgement loss of the seal while a valid
target anchor remains is contradictory and rejects in the unsealed mode.
An external simultaneous removal/corruption of all commit evidence can be
indistinguishable from an interrupted uncommitted append; the native crash
model excludes such arbitrary coordinated mutation. Physical media and
power-loss qualification remain open.

## Bounds and qualification obligations

For F images of P bytes, pre-arm verification and staged transfer each
require O(F·P) checked byte work and I/O; no complete WAL image copy or WAL
readback occurs. The minimum main write volume remains F·P, whereas the
physical WAL extent is at most 16 KiB + 48 bytes. Digest composition is fused with already
required validation. Window scratch is O(W·P) for the existing fixed W
frame bound, retained metadata O(1), staged private owner O(F·P). The
synchronous path adds two full synchronization requests relative to ordinary
alternating commit. Sealed recovery checks O(F·P) bytes but writes only
anchor copies and retirement metadata. Unsealed recovery validates the
ordinary bounded base boundary and can truncate without scanning the
provisional tail. Fallback before arm retains the ordinary path and quota;
no failed armed intent can be retried through ordinary transport without
reopen. The 4,096-frame threshold is an opt-in qualification starting point.
Default dispatch still uses ordinary or separately admitted retained redo.

Verify independent wire and digest oracles, every exact framing cut,
incomplete prepared metadata with unexpected extension, partial/full
provisional data before seal, each native sync and transfer cut, all short
seal prefixes and complete malformed seals, valid seal with missing or
changed data, unrelated and stale anchors, base-root damage, quota and
fresh-root fallback, retained-prefix drain, concurrent old epoch visibility,
interrupted rollback and anchor-repair retries, and acknowledged-state
monotonicity in a finite transition exploration. Measure paired native
Release against the exact preceding source across short, threshold and
large staged cases, including 1,000,000 × 30 rows, exact SQL oracles,
commit and final checkpoint latency, logical/physical writes, CPU, peak RSS,
reopen, durable outcomes and the extra root page. A changed default
requires measured benefit plus integrated Release, fault, sanitizer,
race and static-analysis evidence.
