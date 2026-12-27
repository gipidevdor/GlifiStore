# V3 retained redo prefix with synchronous home publication

- Refinement of GFS-STORAGE-001, GFS-TX-001 and GFS-FINAL-PAGED-HTAP-001.
- Composition [alternating anchors](v3-alternating-durable-anchors.md),
  [compact resident redo](v3-compact-resident-wal.md),
  [durable overlap](v3-durable-read-overlap.md) and
  [proposed multigeneration deferred redo](v3-multigeneration-redo.md).

The optional retained-small-redo profile amortizes the sidecar retirement
barrier across successive small synchronous commits. Every acknowledged
generation still has its exact home after-images and alternating parity
anchor fully synchronized. Readers therefore continue to resolve only
through the installed main file. No acknowledged generation depends on
retained WAL bytes for ordinary reads.

## Admission and authority

The locked WAL owner has exactly one of these states:

* Empty, with the original pending empty-open synchronization obligation
  if applicable.
* A completely installed prefix consisting of at most eight consecutive
  records, at most 1 MiB cumulative logical full-record bytes and physical extent,
  and at most the owner's admitted WAL quota. Every record has already completed both
  full synchronization requests.
* A retirement awaiting a successful full synchronization of the empty
  file. An [installed-record fallback](v3-installed-redo-retirement.md) may
  also enter this state immediately after fully synchronized home publication
  with one ordinary or intent record. No new record may be armed before this
  obligation settles.
* The ordinary terminal indeterminate outcome after an armed failure.

Each retained record has the original checked 128-byte header, ordered
full or losslessly compact frames and checked 32-byte footer. Header byte
111 equals one for retention and zero for the ordinary single-record
profile. The field is covered by the existing header and ordered footer
checksums. Value two selects the separate [sealed fresh-tail intent](v3-tail-intent.md)
profile, value three the [metadata-only COW intent](v3-cow-intent.md), and
value four the [fresh deferred home profile](v3-deferred-home-checkpoint.md).
Prefixes admit only their original publication mode; unknown values reject. The retained mode admits only an
alternating target, logical record extent at most 1 MiB, no Reserve pages
in the record, and no old destination except the target RootSet itself
when the ordinary exact predecessor reuse proof admits that destination.
The previous ordinary per-record allocation, diagnostic order, epoch and
full logical WAL quota still apply.

The first retained record begins at byte zero. Pad each retained record
to the next 16 KiB boundary using a checked extension of its physical
length (zero-filled by the native file). Its successor begins exactly
after this canonical zero padding. This avoids starting another native
transfer within the preceding record's last aligned page. A short padded
suffix without a following header can coexist with a complete footer,
but each reached padding byte must be zero. Both physical padded extent
and cumulative logical full-record extent share the prefix cap. Consecutive records require exact previous
target equality with successor base, including identity, root,
high-water mark, generation and mode. Retained prefix byte and logical
counts are owned exclusively by the original write sequencer. Before
arming an ineligible record or a record exceeding the prefix capacity,
retire and synchronize the existing installed prefix. Publication of a
later transaction cannot reuse any bytes of an unretired prefix.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Healthy, checked immutable successor fits the retained prefix | Append exact header, frames and footer at the checked aligned prefix end, extend through its zero padding, and fully synchronize WAL. Apply after-images, write target parity anchor and fully synchronize main. | Armed failures are indeterminate. Success adopts the synchronized target and extends the complete retained prefix. |
| Healthy, prefix cannot admit successor or explicit checkpoint requested | Truncate the installed prefix to zero and fully synchronize the sidecar. Retain the pending obligation until both operations succeed. | Successful retirement releases prefix capacity. A failure is definite with respect to a new transaction: every previously acknowledged target remains installed. Subsequent retirement or write must retry before arm. |
| Healthy, no retained prefix and ordinary profile | Perform existing single-record protocol and synchronized retirement. | Existing checked semantics. |
| Open, ordinary header | Require the ordinary exact single-record extent and preserve its incomplete/complete decisions. | No trailing extension admitted. |
| Open, first retained header | Check the physical cap, cumulative logical cap and number of records. Inspect every complete record, including each frame, its allocation shape and footer, using the existing canonical decoders. Check exact transition between records. | A checked consecutive complete prefix with canonical zero padding, optionally followed by one admitted incomplete record. |
| Open, newest record incomplete and an earlier complete record exists | Require an available complete header of the suffix to bind the preceding exact target and the retained mode, and classify the suffix using the ordinary incomplete extent rule. | The last complete record governs recovery. A malformed complete record or incompatible header rejects; a short header prefix must match all reached known canonical bytes and fit the remaining prefix capacity, and has no authority. |
| Open, at least one complete retained record | Bind only the last complete record to the current main anchors and extent under the existing complete-redo checks. Re-read its frame images at their admitted absolute record coordinates. Perform the ordinary full-sync redo installation, mirrored repair and synchronized retirement of the entire prefix and incomplete suffix. | Exact newest complete target or original recovery rejection. An interrupted repair retains the same recovery authority for retry. |

Each complete retained RootSet is decoded against its recorded envelope
and must bind the header's exact predecessor. Across complete records,
the checked RootSet credit sequences stay identical and an old target
root destination must match the preceding record's retired-root witness.
At recovery, the actual latest base RootSet must also equal its retained
predecessor image's decoded RootSet when that image is available. The
older records' checked frame and root witnesses establish these chain
edges without depending on historical home incarnations that may have
been reused by a later committed record. In particular, the first
record's original base allocation authority may already have been
retired: its checked historical record is not an independent authorization
to replay that earlier transaction, and no reconstruction of its old
home graph is claimed. Only the newest complete record can authorize
writes. The ordinary final-record recovery checks the actual base and
target boundary, including the actual Reserve pages and predecessor
authority. Its exact already-installed base must agree with the
immediately preceding retained RootSet witness when present. Structural
integrity, transition checks and CRCs do not establish authenticity
against arbitrary coordinated replacement of all affected bytes by an
external actor. Device-level persistence and malicious external mutation
remain outside this native exclusive-owner crash model.

The retained mode never allows appending ordinary trailing bytes after a
completed ordinary record. A retained prefix ending at an earlier
generation cannot override a newer installed anchor: the existing exact
base/target or exact historical-peer binding rejects. A truncated current
record cannot erase the evidence of a published newer generation through
the ordinary incomplete/extent checks. The protocol relies on the same
native exclusive owner and full synchronization guarantees as ordinary
redo; arbitrary post-acknowledgement loss of bytes outside this model
remains corruption. Under an interrupted append, the previously
synchronized prefix stays unchanged. Under an interrupted retirement,
the synchronized latest home boundary is sufficient for ordinary empty
WAL admission or the retained complete recovery path. No later record
starts until retirement synchronization completes.

An explicit checkpoint requires exclusive file and writer access. It can
retire the prefix while transactions retain earlier roots, since no
retained reader uses WAL bytes. Closing the owner performs no hidden I/O;
the caller can checkpoint before close, or reopen can reconcile the
remaining complete prefix. The original clean empty-WAL profile remains
available for existing raw callers and system comparisons.

## Bounds and verification

For R retained records and F total complete frames, inspection performs
O(F·P) checked byte work and I/O in bounded windows, where P is the page
size. There are at most eight records and at most 1 MiB of cumulatively
admitted logical bytes or physically padded bytes. Only one prior and one candidate record's metadata
are held during recovery inspection. Record coordinates and quotas are
checked before transfer; the same bounded compact offset array remains
relative to the exact record start. Normal append transfers the admitted
new record and complete main after-images without rereading the prefix.
The normal retained route uses one WAL and one main full synchronization,
plus one WAL retirement synchronization per drained prefix. The synchronous
ordinary path remains the fallback for large, mirrored, credit-changing
or otherwise ineligible records. No extra data page copy, native worker,
reader resolver, persistent index, unbounded log or generation queue
is introduced.

Verify the wire discriminator, rejection of ordinary trailing bytes,
consecutive and nonconsecutive prefixes, compact and full record coordinates,
exact logical and physical quotas, incomplete suffixes, corrupted earlier
and later records, stale main binding, native transfer/sync cuts after each
record and during retirement, recovery repair retries, read visibility,
previous snapshots and copy/reopen after explicit checkpoint. Compare
acknowledgement latency, throughput, final checkpoint, reopen, peak RSS
and writes against the actual preceding source before any default change.
Physical media durability qualification remains open.
