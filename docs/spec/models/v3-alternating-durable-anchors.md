# V3 alternating durable anchors

[ADR 0075](../../adr/0075-v3-alternating-durable-anchors.md) refines the
[file foundation](v3-file-foundation.md), [root retirement](v3-root-set-retirement.md)
and [durable overlap](v3-durable-read-overlap.md) models. The authoritative
root and its exact after-images still become visible after durable WAL
installation and synchronized retirement. The writer owns the same locked
main and WAL descriptors. Each synchronization remains the native full
request in [ADR 0009](../../adr/0009-macos-full-sync.md).

## Checked descriptors

Define the anchor tuple `A = (g, H, I, root, mode)`. Mode zero denotes the
ordinary mirrored installation; mode one denotes alternating installation.
The anchor encodes mode at byte 68 (after its existing CRC). The remaining
reserved suffix stays zero. The WAL header encodes the exact base and target
modes at bytes 108 and 109. The ordinary frame mode retains bytes 110
onward as zero; the [compact resident mode](v3-compact-resident-wal.md)
uses the explicit framing coordinate and stored extent. All modes are
covered by the existing CRCs. The canonical generation-zero anchor retains
mode zero, no physical RootSet and zero extent.

The RootSet prefix encodes its anchor's mode at byte 66 and retains zero
bytes 67 through 71. Mode zero retains exactly its existing body geometry,
including the optional qualified predecessor. Mode one requires no
predecessor suffix for generation one, whose preceding descriptor is the
canonical generation-zero anchor with the same identity. For generation
greater than one, encode the exact qualified predecessor reference
followed by its complete little-endian u64 high water, its one-byte anchor
mode and seven canonical zero bytes. The 32-byte suffix follows the
bounded existing Reserve IDs. The predecessor generation is `g-1`, with
identity `I`, a valid root and high water no greater than `H`. Its mode can
be zero or one. The mode-one RootSet decoder requires this exact geometry
and checked descriptor before lending any root reference. The mode-zero
RootSet retains its previous optional predecessor validation.

The maximum body remains bounded by 72 + 8×256 + 32 bytes. No native object
layout is persisted. An invalid mode, reserved byte, extent, null/non-null
shape or predecessor coordinate rejects at its existing typed envelope
or RootSet boundary. The canonical mode-zero bytes are unchanged. A commit
from an alternating base requires an alternating successor. A new
alternating RootSet's predecessor descriptor must exactly equal the WAL
base, including mode and high water. The canonical empty base also follows
that rule. The old mirrored transition, including its legacy optional
predecessor, remains available for a mirrored base and successor.

## Authority and guarded transitions

Let slot `s(g) = g mod 2`. The equal pair `A_g,A_g` remains a valid
stable pair for either admitted mode. A stable unequal pair is admitted
only for alternating `A_g` in slot `s(g)` and its exact persisted
predecessor `A_(g-1)` in the other slot. The preceding RootSet is a typed
historical witness, with its precise persisted extent and mode, and is
never selected as a second SQL snapshot by open. Its old descendants and
credits may have been replaced under ordinary allocation authority. The
current RootSet, its immediate roles, current credits and predecessor
page are validated through their existing checked readers. The physical
file extent must exactly match `A_g`. A divergent mode-zero high anchor,
an invalid peer, nonadjacent or unrelated valid anchor, wrong parity,
missing sidecar, or mismatching predecessor descriptor rejects. This
admission does not infer a current root from an older descriptor alone.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Healthy mirrored or alternating base; private successor | Complete existing checks on extent, frame locations, role/credit/reclamation authority, target boundary and live epochs. Verify the alternate predecessor equals the complete exact base. Settle any existing deferred empty-sidecar synchronization. | Prepared or definite rejection without changing the paired files. |
| Prepared | Arm the transaction, truncate the WAL, emit its exact ordered logical frames under the admitted framing mode and footer, and synchronize. | Checked complete durable redo or armed indeterminate result. |
| Durable redo, alternating successor | Install all after-images in order. Write the target anchor to slot `s(g+1)` and synchronize main. A checked base was present in the other slot before the write, either as the other equal anchor or the higher alternating anchor at `s(g)`. | Durable target anchor and after-images, with an independently preserved exact base anchor. |
| Durable redo, mirrored successor | Apply the existing two-anchor write and sync sequence. | Both target anchors durable. |
| Durable target | Truncate and synchronize the WAL. | Retired WAL and durable target; atomically adopt the in-memory publication under the existing gate. |
| Opening with admitted empty or incomplete WAL | Require an equal valid pair or the alternating pair defined above. If the incomplete header exists, its exact base equals the selected higher anchor. Admit exact main extent, current boundary/credits and predecessor. Retire only the admitted incomplete WAL. | Selected committed owner, or rejection preserving files. |
| Opening with complete WAL | Require at least one valid anchor exactly equal to its base or target. Other valid anchors ordinarily equal base/target. The only additional admitted peer is the base's exact persisted predecessor in the other slot when the alternating base anchor is present at its parity slot. Validate the full archive, extents and preserved base RootSet before accepting that peer. | Exact recovery binding or corruption, retaining rejected bytes. |
| Complete WAL with additional preceding anchor | Verify the peer's complete tuple against the checked base RootSet predecessor. If that preceding root page remains intact, check its exact envelope and historical body against that descriptor. Only the already authorized target RootSet reuse may occupy the predecessor address; the original torn/new-incarnation allowance remains tied to that exact WAL target. | The base RootSet's full witnessed descriptor authorizes the stale anchor even when its own physical predecessor page is being replaced. |
| Admitted complete redo | Check the ordinary allocation transition and overlay target, including exact alternating predecessor relation. Reapply the full archive. Repair the invalid or stale slot first if present; otherwise preserve the existing valid target or one base while writing the other slot. Synchronize each target anchor before the next write, then retire and synchronize WAL. | Equal durable target anchors and exact recovered target. A post-arm failure retains the existing indeterminate outcome. |

The early legacy disagreement check remains before base/root I/O when
the relevant anchor descriptors use mirrored mode. Alternating divergence
first admits both checked anchor envelopes, parity, adjacent generations,
identity, nondecreasing extent and the incomplete header's exact base.
Only then does the ordinary current boundary check admit its complete
predecessor witness. Stable selection never scans an older graph or
tries an alternate generation after a reached failure. Missing and malformed
sidecars retain the existing namespace and validation ordering; an unequal
pair specifically requires the sidecar used by the alternating authority.

## Returned failures and crash cuts

- A definite pre-arm failure leaves the selected root, anchor slots and
  WAL unchanged. A deferred existing-empty-sidecar synchronization remains
  retryable before arm.
- Before complete redo synchronization, no home install can occur. The
  equal or alternating base pair remains the admitted stable root for
  empty or admitted incomplete redo. Complete valid redo can roll forward
  under the ordinary rule when its original sync acknowledgement was cut.
- During home application, the exact base RootSet remains preserved. An
  earlier peer can name the address being overwritten by the authorized
  predecessor reuse; the checked base's full witness binds its historical
  coordinates, while the complete archive authorizes the replacement.
- During the target anchor write or its synchronization, the exact base
  anchor in the other slot remains intact. A torn target slot or an
  unchanged stale peer is repairable from the complete WAL. A complete valid
  target can also be the surviving exact binding during recovery.
- After successful target/main synchronization, target after-images and
  its anchor have completed the required native durability request. The
  WAL remains the complete recovery authority until retirement. After
  retirement synchronization, the selected alternating/equal pair alone
  admits the same acknowledged generation as the stable boundary.
- Every returned armed transfer, sync or diagnostic-allocation failure
  poisons the live authority before returning indeterminate. Reopen applies
  the original exact redo, incomplete or malformed decisions. Missing
  exact bindings and conflicting valid alternate descriptors reject.

The [compact resident redo](v3-compact-resident-wal.md) mode can shorten
the stored WAL while retaining each complete logical frame and the same
anchor authority. The [metadata-only COW intent](v3-cow-intent.md)
uses the same exact anchor and predecessor geometry with its separate
provisional fresh-tail recovery authority and mandatory retirement before
acknowledgement. Normal installation writes one fewer fixed 16 KiB anchor and requests one
fewer full main synchronization, from four to three full file syncs per
commit. Recovery retains its ordinary dual-copy repair. Admission uses
constant-size descriptors and the existing predecessor read; there is no
new unbounded index, file, task, epoch or retry. Existing work/space bounds
for F page after-images and their physical transfer remain O(F·P), where P
is page bytes. The changed protocol adds at most 16 bytes to the existing
16-byte predecessor suffix and no new page. Durable read overlap retains
the same file gate, immutable old-root scope and predecessor reuse guards.

Verify independent mirrored and alternating canonical wire bytes, exact
predecessor extent/mode and unknown/reserved bytes, migration, both parity
slots, old-mode divergent/invalid rejection, wrong stale peer and missing
sidecar, incomplete and complete archives, torn target slots, old/target
predecessor reuse and malformed historical descriptors, every reached
native transport/sync/retirement fault, exact recovered after-images and
older pinned roots. Measure native sync counts, serial and mixed writer
latencies, service rates, write traffic and RSS against the actual prior
source with matching full-sync/checkpoint boundaries. Physical power-loss
and device qualification remain open.
