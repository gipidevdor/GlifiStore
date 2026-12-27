# V3 fresh-tail COW publication with a metadata-only intent [I]

Optional implementation-derived refinement of GFS-STORAGE-001, GFS-TX-001 and
GFS-FINAL-PAGED-HTAP-001. [ADR 0087](../../adr/0087-v3-cow-intent.md)
composes the [alternating anchor](v3-alternating-durable-anchors.md),
[sealed tail intent](v3-tail-intent.md), [retained redo prefix](v3-retained-redo-prefix.md)
and [durable overlap](v3-durable-read-overlap.md) models.
Implementation authority is in `src/storage/paged/wire.cpp`,
`replay.cpp`, `file.cpp` and the checked fresh-root placement in the
catalog writer. The local native wire, file, fault and finite-model
suite exercises this protocol; formal refinement and media qualification
remain open. The ordinary immediate-retirement profile described below is
refined by [ADR 0097](../../adr/0097-v3-installed-redo-retirement.md) when
optional deferred checkpoint admits its [installed-record retirement](v3-installed-redo-retirement.md).
That profile acknowledges only after the same complete home barrier and settles
the marker before a later arm.

## Authority and initial guard

The existing exclusively owned main and WAL descriptors, single writer,
immutable private image owner and publication gate retain their authority.
The COW mode is a live owner's admitted transport choice; persisted
mode information belongs to the WAL header. The optional broad preference and
[automatic large SQL selection](v3-consuming-staged-publication.md)
share the same guarded transition and recovery model. Let B be the actual published
base anchor and checked RootSet, and T its exact next alternating anchor.
Require an empty Reserve credit set and no allocator ledgers in both B
and T. The F target images occupy exactly the positive fresh interval
`B.high_water+1 .. T.high_water` in ascending ordinals. Only the last
image is a RootSet, at T's final high-water address. No Reserve image,
old address, or other RootSet qualifies. The existing per-page, ordered
checksum, bounded logical WAL extent, physical file quota, target boundary,
predecessor, retained epoch and exact allocation guards all apply.
Before arm verify both actual stable anchors, the unchanged base RootSet
and previous-root witness and exact physical base extent. The owner settles
any installed retained prefix and pending empty-sidecar synchronization
before using the record. The original full-image quota remains required
although the logged physical extent is only 160 bytes.

The catalog writer's final private preparation may prefer a fresh final
RootSet after considering the actual remaining extent, frame threshold
and empty credits. The ordinary reused RootSet plan remains valid for
ineligible shapes and for a fresh-root capacity shortfall. No private
image is modified by recovery. A grouped logical publication, when it
has separately validated each participant and prepared one exact target
RootSet, may use this same storage transition for that one target.
Storage does not infer a group, create a second writer, or publish
intermediate roots.

## Wire and ordered transitions

The existing V3 128-byte WAL header's checked publication byte 111 has
value three for COW intent. All offsets are little-endian. The compact
framing field is zero. Its exact 32-byte footer contains the checked
target generation, F and CRC32C over the header followed by the virtual
canonical full frames, including each complete page image. The complete
record is exactly 160 bytes. There is no padding, image frame, commit
seal or trailing extension. Header and footer checksum, reserved bytes,
extent and logical quota are checked before using their coordinates.
Values zero, one and two retain the ordinary, retained and sealed
intent contracts respectively. Old readers reject the unknown
nonempty mode. Main anchor and page encodings are unchanged.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Healthy, admitted private successor and exact paired base | Arm the existing writer, write the checked single metadata record, fully synchronize WAL. | Prepared marker. Failure after arm terminates the writer indeterminate. Main is untouched until marker synchronization succeeds. |
| Marker synchronized | Transfer the admitted checked immutable images once into their fresh destinations, recompute exact ordered virtual-frame digest, require its prepared match and actual target extent. | The original root and predecessor remain intact; tail is provisional. No complete-image WAL is written. |
| Marker synchronized, exact fresh data transferred | Write T's parity anchor, fully synchronize main. | Synchronized target main anchor and complete data. Before successful main synchronization a reached target anchor alone grants no committed authority while the marker exists. |
| Synchronized target | Truncate WAL to zero, fully synchronize retirement, adopt the already checked target epoch and publish. | Success and acknowledged generation T. The immediate-retirement profile requires retirement before acknowledgement; every profile requires it before any later writer may reuse pages or sidecar. |
| Earlier reader overlaps preparation/transport | Resolve its exact admitted immutable epoch only. All previous data and predecessor addresses are preserved; the new epoch has no acquire authority before publication. | The same earlier generation remains readable. |

A successful native COW intent requests WAL, main and WAL full
synchronization in that order. Unlike the separately sealed tail mode,
the fresh pages and target anchor share one main barrier. This is safe
because the durable prepared marker precedes both, and acknowledgement
requires their common barrier. The default COW profile also synchronizes the
empty sidecar before acknowledgement.
A complete or even independently valid target anchor can coexist with
partial data before that barrier. The recovery relation below is the
same authority for every such state. A failed armed operation cannot
retry via the ordinary transport until reopened. A definite pre-arm
failure preserves the transaction's stable base and does not arm a
successor; any deferred retirement failure retains its existing checked
pending obligation. Closing never adds a hidden durability operation.

## Recovery and failure outcomes

Require the actual existing WAL descriptor. An incomplete header or
metadata footer has no authority for main changes and uses ordinary
incomplete-WAL admission with exact base anchors, main extent and
boundary. A complete canonical marker, including one whose original
sync acknowledgement was cut, grants the following bounded provisional
transition only.

Always require B exactly at parity `B.generation mod 2`. The other slot
may be its exact equal copy, its exact alternating predecessor, T exactly,
or an invalid slot potentially modified by the armed target write or
an interrupted restoration. A valid unrelated peer, absent exact B
binding, changed checked base boundary or previous-root witness,
nonempty base credit/ledgers, and actual extent outside B through T
inclusive reject before mutation. The exact predecessor is decoded from
B's checked RootSet. The preparation never overwrites B's slot or any
old content. The complete marker grants repair authority only over the
other slot and the new interval while the untouched base survives.

* A physical extent short of T, or reached complete extent whose fresh
  images fail their canonical qualified envelope, permitted role or
  ordered digest, is provisional. A failed actual positional read or
  other I/O outcome rejects; it does not establish a false content
  predicate. Independently checked base defects reject. Restore the
  non-base slot to an exact equal B if it is invalid or names T. A
  surviving exact B/predecessor pair may be left in place. Truncate only
  the provisional tail to B's exact extent, synchronize main, retire
  and synchronize WAL. The live owner adopts B. An interrupted repair
  retains the exact prepared marker and untouched base slot; the same
  guarded restoration can run again with partial peer or truncation.
* A full physical tail with exact admitted qualified pages, roles and
  ordered image digest permits roll-forward independently of which
  valid or invalid permitted peer is reached. Validate the target's
  checked RootSet, its exact B predecessor and immediate boundary roles,
  empty credits and absence of allocator ledgers. A contradiction at
  that boundary after matching the full digest rejects. Synchronize
  the existing prepared marker and descriptor binding before the first
  recovery mutation. Write T's parity slot, synchronize main, then
  retire and synchronize WAL. The untouched B anchor stays present
  until retirement. No home data image needs rewriting. An interrupted
  repair sees the same complete marker, exact B and complete tail, and
  can repeat without requiring a second target anchor copy.

For both recovery branches, a failure before mutating bytes returns the
specific rejection; after recovery is armed a failed transfer or sync
returns indeterminate. Recovery performs no unbounded retry. An empty WAL
always follows the pre-existing strict two-checked-anchor and exact
selected-extent rule. A corrupted acknowledged anchor without its marker
cannot invoke provisional rollback. Main tail truncation is never
admitted in empty/incomplete-WAL mode.

## Safety model and bounds

The exclusive descriptor owner and ordered full-sync assumptions are
those of the existing native crash model. Before marker synchronization
no home transfer starts. Between marker synchronization and successful
main synchronization both the target anchor and all fresh bytes are
provisional. A native crash may expose any incomplete prefix or torn
content in these private destinations. The ordinary bound base remains
unchanged. After successful main synchronization the exact checked
complete target data and target anchor endure; after WAL retirement sync
the immediate-retirement profile acknowledges the target generation. Under
the native crash model a surviving prepared marker with incomplete provisional
content can arise only before successful home synchronization. Installed-record
retirement also acknowledges the complete synchronized home while preserving
the marker and its independent base until retirement.
The complete marker with a matching full tail may also authorize
roll-forward of an unacknowledged operation. The immediate-retirement profile requires an acknowledged generation's marker
to be absent. The optional installed-record retirement profile permits it to
survive with a fully synchronized home. No later writer starts while any
preceding marker can survive. The mode cannot distinguish arbitrary coordinated external
replacement of all relevant durable bytes, stale marker resurrection,
or post-sync device loss outside this native crash model. CRCs establish
checked integrity within the model and are not an authentication scheme.
Physical media power-loss qualification remains open.

For F fresh images of P bytes, pre-arm and live transfer take O(F·P)
checked byte work and I/O using the existing immutable staging owner
and bounded transfer window. The minimum main data write F·P still
applies, plus one parity anchor P. The physical WAL write is exactly
160 bytes independent of F. No new per-image retained index is needed.
Recovery uses O(F·P) checked byte work and I/O in the full-tail case;
a short-extent rollback requires no provisional image traversal. It
writes at most one anchor, performs bounded file truncation and the
specified barriers, and keeps O(W·P) window scratch for the existing
constant W plus bounded base/target descriptors. Failed content checks
and fallback retain the existing ordinary limits and diagnostics at
their respective admission boundaries. No new waiting participant,
page-reuse horizon or background progress assumption is introduced.

Verify independent wire bytes and checksum oracles, exact marker
truncation, invalid framing and trailing bytes, native fault cuts at
both metadata transfers and all three synchronization requests, fresh
page transfer and torn anchor cuts, exact rollback with premature valid
T anchor, strict rejection on conflicting base or peer, full-tail
roll-forward, fault cuts and repeatable recovery in both branches,
strict empty-WAL corrupted anchor rejection, logical quota, old-reader
visibility, fresh-root fallback, retained-prefix drain, and independent
native requested-write and synchronization counters. An executable
finite transition exploration must preserve acknowledged generations
with arbitrary provisional data/anchor persistence before the main
barrier. Native Release paired measurements must distinguish small,
large, optional fallback, peak resident memory, checkpoint, and exact
SQL result/reopen boundaries. The actual implementations of the direct
wire oracle, exact file and native fault witnesses, and finite exploration
are in `tests/paged_wire_tests.cpp`, `tests/paged_storage_tests.cpp` and
`tests/paged_protocol_model_tests.cpp`. The dedicated public SQL protocol
witness is in `engineering/evidence/native-v3-group-cow-2026-12-22/cow_commit_probe.cpp`.
