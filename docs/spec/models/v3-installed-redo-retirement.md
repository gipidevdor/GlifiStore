# V3 deferred retirement of a synchronized home publication [I]

Requirements `GFS-STORAGE-001`, `GFS-TX-001`, `GFS-FINAL-PAGED-HTAP-001`.
Decision [ADR 0097](../../adr/0097-v3-installed-redo-retirement.md).
Implementation: [file owner and transport](../../../src/storage/paged/file.cpp) ·
[finite protocol witness](../../../tests/paged_protocol_model_tests.cpp) ·
[native fault witness](../../../tests/paged_storage_tests.cpp).
Composition: [deferred home checkpoints](v3-deferred-home-checkpoint.md),
[retained redo](v3-retained-redo-prefix.md), [COW intent](v3-cow-intent.md),
[sealed tail intent](v3-tail-intent.md), [alternating anchors](v3-alternating-durable-anchors.md).

## Authority and guards

The existing serialized exclusive file and transactional writer retains ownership of
both descriptors, the current admitted RootSet and epoch, the publication gate and
borrowed private images. The optional `enable_deferred_checkpoint` preference
continues to admit bounded fresh mode-4 prefixes under all existing rules. If
mode 4 is ineligible, the same preference first admits the existing bounded
installed-prefix mode 1 where its independent unchanged-credit and
predecessor-reuse checks succeed. Other admitted writes can use an existing
ordinary full-image, sealed or metadata-only COW transport, with its existing
placement, role, allocation, frame and extent
checks. When such a write would settle and synchronize retirement immediately,
the preference may instead acknowledge an already synchronized home installation
with one complete existing record still in its sidecar. The persisted publication
discriminator and main/WAL codecs are unchanged. This state never grants permission
to append to or replace the record before synchronizing its retirement, nor to
replace earlier admitted epochs. The single-record logical and physical quotas
of the selected transport remain in force.

## States and transitions

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Healthy, admitted successor, earlier retirement settled | Arm the ordinary or intent transport, write and synchronize its existing record, install and synchronize the exact target data and every anchor required by that transport. | Failure before the last main barrier is the original post-arm indeterminate outcome. |
| Target home synchronized, optional preference active, immediate retirement otherwise due | Set the retirement-pending obligation under the same exclusive publication gate, adopt the checked target and epoch, acknowledge. | The ordinary full-image or intent record is unchanged, and the complete main generation is durable under the existing native synchronization assumption. |
| Pending installed record, read or close | The reader resolves the published qualified main epoch. Closing releases descriptors without hidden I/O. | Exact immutable visible generation; reopening uses the existing record classification and recovery. |
| Pending installed record, checkpoint or admitted later arm | Truncate the sidecar, synchronize the actual locked descriptor and clear the pending flag only after successful synchronization. | Success preserves the same main generation. Failure returns definite I/O, blocks every later arm and retains the obligation; no extra main synchronization or anchor write is required. |
| Pending installed record, crash during retirement | The complete synchronized record may survive or the sidecar may already be empty. | Existing ordinary, sealed, COW or strict empty recovery resolves the synchronized target. A failed recovery remains retryable on reopen. |

A successful alternating ordinary or COW write requests WAL then main full
synchronization before acknowledgement; a mirrored ordinary write retains both
main barriers. A sealed intent retains all its prescribed preparation, seal and
anchor barriers. Explicit retirement still requests one WAL synchronization.
Moving the retirement barrier out of acknowledgement does not change the total
number of barriers when the same caller immediately checkpoints, and consecutive
fallback writes still settle the prior record before the following arm. Mode-4
prefix append and checkpoint transitions remain unchanged. The mode-1 fallback
amortizes a single retirement across its original maximum eight records and
one MiB physical/logical cap.

## Retry after an interrupted standalone retirement

For GFS-STORAGE-001 and GFS-TX-001, exercise the three standalone records
in `interrupted_installed_retirement` in `tests/paged_storage_tests.cpp`.
Start from an acknowledged home generation. A checkpoint cut before WAL
truncation returns a definite I/O error. Close the owner and carry the same
main and sidecar files forward through every transition.

| Reached cut | Required visible state and result |
| --- | --- |
| Recovery fails before truncation again | Indeterminate open after repair. Complete original WAL. Ordinary redo and sealed tail have mirrored target anchors. COW preserves the independently required prior slot. |
| Next recovery truncates but misses the WAL barrier | Indeterminate open. Exact repaired main image, visibly empty sidecar. A surviving complete WAL after real device loss would require the preceding recovery branch again. |
| Ordinary reopen | A healthy owner sees exactly the acknowledged descriptor and zero outstanding records. An empty binding can still require synchronization before reuse. |
| Explicit settlement interrupted at that empty WAL barrier | Definite I/O failure. Preserve the descriptor and zero count. A successful retry must reach the same descriptor barrier before clearing the empty binding. |
| Further clean reopen | The same descriptor, main bytes and empty sidecar. No successor was armed. |

Use the native fault observer to require each attempted cut. Compare both
files against independently encoded bytes at each boundary. Charge the
ordinary validation and reached repairs separately on every open. Storage
for this fixed sequence is bounded by the existing fixture and one retained
record. These synchronous refusals do not qualify physical power loss.

## Invariants and bounds

The only newly admitted healthy pending-record state has completed every required
home barrier and retains the exact installed target as its current epoch. The
pending flag is established before publication and cannot be cleared by a read,
private preparation, failed truncate, failed synchronization or destruction.
If the record is a COW marker, its independent fresh base and predecessor remain
physically protected until retirement; the already synchronized tail is complete
and matches the marker digest. Its existing provisional recovery only permits
rollback in the event of incomplete unsynchronized content. The native crash
model assumes successful synchronization preserves all admitted bytes; corruption
or device loss after that synchronization, while a provisional COW marker still
exists, can be indistinguishable from an unacknowledged provisional tail and is
outside this crash guarantee. The existing checked integrity and file admission
authority remains in force, with no claim of authentication or arbitrary
post-sync media-loss detection. Physical device qualification remains open.

The retained state adds one boolean owner obligation (shared with retryable
retirement), no duplicate image owners, cache, extra record allocation, worker,
or waiting participant. For F target frames of P bytes, validation and image
transport remain O(FP) time and I/O with the existing bounded scratch window.
Ordinary sidecar retention is bounded by the admitted WAL quota; the metadata COW
record retains 160 bytes and a sealed intent retains its existing fixed extent.
Explicit retirement does O(1) checked truncate/sync work with zero new data or
anchor writes. A later otherwise-admitted write performs at most that same
retirement before arm, and reports its failure without publishing a successor.
The ordinary retry, reclamation and snapshot participant bounds remain unchanged.

Native witnesses must verify exact bytes with ordinary reused destinations and
large staged COW, mirrored and alternating anchors, sync traces split at commit
and checkpoint, earlier snapshot visibility, reopen with the complete marker or
empty WAL, fault cuts before and after retirement truncate/sync, next-arm blocking
and retry, existing mode-4 prefix drain and fallback, and unchanged immediate
retirement when the preference is absent. Extend the finite COW transition
exploration to admit acknowledgement after the main barrier, requiring the
complete synchronized target for every subsequent recovery and disallowing a
new arm while the marker may survive. Paired native performance separates
acknowledgement from explicit checkpoint, including peak residency and whole
transaction duration.
