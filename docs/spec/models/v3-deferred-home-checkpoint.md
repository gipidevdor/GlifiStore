# V3 deferred home checkpoint [I]

Requirements `GFS-STORAGE-001`, `GFS-TX-001`, `GFS-FINAL-PAGED-HTAP-001`.
Composition: [retained redo](v3-retained-redo-prefix.md), [alternating anchors](v3-alternating-durable-anchors.md), [durable overlap](v3-durable-read-overlap.md).
Decision [ADR 0093](../../adr/0093-v3-deferred-home-checkpoint.md).

## Authority and admission

The existing serialized exclusive file writer owns the main and sidecar descriptors,
live anchor and immutable epoch registry. An optional mode can acknowledge a
bounded prefix of strictly fresh successors using full logical redo. Each target
is alternating, at base generation + 1; each frame names its consecutive fresh
address, with the final frame the sole RootSet. Both roots have empty allocation
credits and ledgers. Reused destinations, reclamation and other modes remain on
existing publication routes; [installed-record retirement](v3-installed-redo-retirement.md)
refines their acknowledgement after a fully synchronized home boundary. The
logical full-frame quota, actual padded length,
maximum eight records and one MiB cap all apply. The private page plan and ordinary
ordered checks, including immediate root roles and exact predecessor witnesses,
remain authoritative. Compact frame storage is permitted under the ordinary
checked codec. Main data transfers complete synchronously before acknowledgement;
readers continue to use their existing qualified main page resolver and immutable
epochs. No reader borrows sidecar bytes. No external process may access the file
outside the existing exclusive descriptor ownership contract.

## State and transitions

New checked WAL publication discriminator 4 denotes deferred home records. The
record framing, header/footer digests and page-aligned zero extension match the
retained redo format. A prefix consists entirely of this mode, with exact
consecutive anchor bindings. Older readers reject an unrecognized nonempty WAL.
The main wire stays V3. The installed-prefix state tracks the original stable
base, current logical target and cumulative extent. The original base pages are
immutable until all records are retired.

A short successor header must match every reached fixed coordinate, including
the target birth. Once the target high-water field is complete, the derived
fresh extent must fit the remaining logical frame budget. Reached target-root
ID and frame-count bytes must match that exact extent. Fully reached compact
geometry must be admitted by the same frame and saving bounds as a complete
header. An incompatible suffix rejects before retirement or main mutation.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Healthy, admitted successor fits a fresh prefix | Write complete checked redo and padding, fully synchronize WAL; apply all fresh home images through the ordinary checked transport. Do not write main anchors or synchronize main. | Publish only after successful home transfer. Durable WAL covers every acknowledged page. An armed I/O failure poisons the owner and returns indeterminate. |
| Healthy prefix, compatible successor fits count/byte limits | Append at the synchronized aligned end, perform the same transition. | Every acknowledged epoch reads the fully transferred main pages; untouched previous pages remain available. |
| Prefix full, incompatible successor, or explicit checkpoint | While holding exclusive file and writer authority, install the current target anchors with ordered full main synchronizations, preserving one exact original-base or target anchor throughout. When a single successor and its base parity survives, use ordinary alternating installation. Otherwise use mirrored target repair. Retire and fully synchronize WAL only after the complete main boundary is durable. | Empty prefix; previously acknowledged data remains durable. A failed checkpoint is retryable, retains its pending obligation and blocks every later arm until settlement. |
| Closed without checkpoint | Release descriptors without hidden I/O. | The synchronized complete redo chain remains the durable authority. |
| Open, deferred prefix present | Inspect all complete records and at most one compatible incomplete suffix. Require exact chain, checksums, fresh frame destinations, root roles, credits, complete bound base and a surviving permitted anchor. Before mutation verify every target boundary using a checked overlay over the original main base and the admitted ordered records. Main may be truncated anywhere between original and latest complete extents. | Rejection preserves bytes. An admitted chain grants authority for every fresh page in the prefix, including for previously acknowledged generations. |
| Admitted recovery | Bind and synchronize the actual sidecar, replay every complete record in generation/frame order, then install mirrored latest anchors in an order preserving an exact surviving original-base or latest anchor; fully synchronize each, then retire/synchronize WAL. | Latest complete successor is recovered exactly, including crashed checkpoint and torn target anchors. I/O failure after arm is indeterminate and retryable on reopen. |
| Incomplete first record | Existing strict clean/incomplete anchor/extent admission applies. No home byte can have changed before a complete synchronized record. | Stable base or exact corruption rejection. |

## Invariants and refinement obligations

At each acknowledgement, the synchronized chain contains every new page from its
unchanged original base to the live epoch. The acknowledged pages have all been
written to main, but no durability conclusion depends on their persistence before
checkpoint. No page from the base or an earlier record can be modified. The
existing page/epoch safety and exclusive writer ordering hold. A later short
record cannot erase the checked earlier prefix. A full but invalid record rejects.
A complete record may be recovered even if its caller never received success.
An admitted checkpoint never replaces both anchors without a successful sync
between them. An interrupted repair with a surviving latest anchor can revalidate
the entire chain from original base pages even if its original anchor has been
replaced. Valid unrelated anchors reject, including stale prefixes that omit a
newer acknowledged anchor. As with ordinary redo, arbitrary coordinated external
replacement and post-sync device loss are outside the exclusive-owner crash model;
physical durability qualification remains open.

For R <= 8 and F checked frames, logical and stored padded bytes are each at most
one MiB. Live append retains constant bounded owner metadata and transfers O(F P)
bytes for page size P, using existing workspace and checks. Checkpoint writes at
most two anchors, requests one or two main barriers and one WAL retirement barrier.
Recovery stores at most R checked record descriptors with locations. Each target
boundary consults a binary search by monotonically increasing high water and exact
birth, with O(R log R) bounded lookup work plus O(F P) checked byte work and I/O.
All complete frames are checked before any mutation and reread during recovery.
No eviction, background worker, unbounded log or retry loop is introduced.

Witnesses: small/large or reused fallback; complete and partial prefix; short/torn
home extent; stale or unrelated anchors; corrupted earlier record/target role;
read and sync failures before and after arm; checkpoint retry after either anchor
write or retirement; pinned snapshot and reopened exact results; cap rollover;
mode switches; sync trace and paired native latency/throughput/RSS/write counts.

## Interrupted retirement of replayed deferred records [I]

For a two-generation acknowledged prefix, begin with the exact base main file
and complete aligned sidecar. Traverse the ordinary checked recovery under
both explicit and automatic small-commit policies. The first sidecar barrier
binds the admitted redo before replay. Both home anchors and the complete
latest main extent must already match their independently encoded images
before recovery attempts to truncate the sidecar.

| Interrupted recovery boundary | Visible bytes after the injected return | Reopen obligation |
| --- | --- | --- |
| Before WAL truncation | Mirrored latest main, full checked chain | Revalidate and retire the chain. |
| After truncation or before the second WAL barrier | Mirrored latest main, empty sidecar | Admit the installed target. Also replay the preserved archive as a separate possible surviving pre-sync image. |
| After the second WAL barrier | Mirrored latest main, empty sidecar | Admit the installed target without resurrecting a retired record. |

Each injected failure after arm is indeterminate. Reopen twice and require
the identical complete latest generation, including both anchors, every
predecessor and successor payload byte, and a zero-length sidecar. The
alternative archive is an independent test input to the existing recovery
authority. The witness grants no new production retry or persistence rule.
Four cuts and two additional sidecar alternatives per policy incur constant
reopens per fixture, bounded by the ordinary checked-chain work, space and
I/O above. These transport faults cannot qualify physical power loss.

## Media failure on a later record of the checked chain [I]

Use the same acknowledged two-generation chain. Cut the second record's
native read on either boundary, first during inspection and separately
during replay after transfer of the first generation. Inspection rejection
must return I/O and preserve both original files. After arm the refusal is
indeterminate. In that case the exact first home extent may be present,
but its authority remains private. The original base anchors and complete
WAL must remain byte-exact. A subsequent healthy open must restore the
second successor, including its qualified predecessor, then retire the WAL.
A second clean open must agree. Neither transport failure can authorize
retiring the chain early or treating a checked second record as torn append.
The cuts distinguish phases by observed main progress. They add constant
test state and four bounded recoveries per policy, with ordinary replay
bounds and the same persistent bytes.
