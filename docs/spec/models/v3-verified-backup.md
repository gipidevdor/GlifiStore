# V3 verified physical backup

This refinement of [file ownership](v3-file-root-ownership.md) and
[current content verification](v3-current-content-verification.md) copies
a single verified V3 owner with the same identity and page incarnations.
There is no new encoding, publication authority or recovery mode.

## States and guards

The caller retains writer authority throughout and reacquires the exclusive
file gate before audit publication and source settlement. It has just
admitted the physical and logical current catalog on this owner. The caller controls
a stable target directory and excludes concurrent name changes, including
renames, alias substitutions, opens and sidecar creation. Source descriptors
and retained epochs remain owned throughout. The target needs a new main
name and a new appended WAL name in the same directory.

1. Reject a poisoned source. Reject an empty, embedded-NUL, memory or
   directory-only destination. Check the main, appended `.wal` and private
   appended `.tmp` names for absence without following final symbolic links.
   An existing entry including a source alias, dangling link or independent
   sidecar rejects before checkpoint or target creation.
2. Settle the ordinary source checkpoint without opportunistic space release.
   Preserve the existing source error and poisoning rules. Check zero redo
   extent, exact main extent and both native anchor slots. The selected slot
   must equal the acknowledged anchor, the peer must coincide or be its
   checked exact predecessor. Empty generation zero has mirrored anchors.
3. After successful settlement and pair checks, the SQL owner releases
   the reader gate once, keeping the writer mutex. A direct file caller
   without a gate retains exclusive authority. Exclusively create and lock
   a private sibling. Copy the full checked extent
   including stale bytes and sparse zeros. Synchronize and require the exact
   length. Reread both images independently and compare every byte. Fail on
   the first shape, transfer or comparison error.
4. Create only a fresh target WAL, lock it, synchronize its empty image and
   synchronize its parent before publishing the main. Alternating anchors
   require this sidecar on normal reopen. Keep both target locks through
   publication. Install the main via exclusive no-replacement link, remove
   the private staging name and synchronize the destination parent.
5. Until installation, clean up only names created here on normal unwinding.
   A crash can strand a private stage or an empty sidecar. A failure after
   main installation reports an indeterminate **target**. Preserve both
   installed names and retain the source's ordinary healthy authority.
   The target always requires its own normal open and validation.

## Reader overlap after settlement [I]

Acquire the writer mutex before the exclusive gate. Follow the
[current audit](v3-current-content-verification.md) reader window for both
walks. Hold the gate for proof publication, admission of the three names,
retirement and verification of the settled pair. A rejection here retains the gate for source health
inspection and any required quarantine. Only a healthy, settled image crosses
the handoff. Release the gate before staging and never reacquire it on this
request. Return directly after target cleanup under the same writer mutex.

Writer ownership prevents another publication, anchor replacement, sparse
release, credit reuse, checkpoint or owner replacement. This protects even
unreachable bytes, which a logical epoch alone cannot protect. The copy
borrows only the immutable main descriptor for checked positional reads and
the captured byte extent. No read lane, epoch registry, source cache, catalog
proof or health update is used by the transfer. Snapshot readers can run
under their existing admission and retention bounds. Both paths use
positional reads on the same descriptor with disjoint scratch. A reader
can overwrite its scratch on a failed page check. A private edit can write
its own staging file. Neither has a main or WAL write capability through
these paths. Admission, verification evidence and poisoning still require
their ordinary source authority. A failed transfer, allocation, target barrier or link
preserves the source, including when the target outcome is indeterminate.
The installed target remains tied to the exact audited generation.

The public result carries a code without a file-pair discriminator.
On `indeterminate`, isolate the target and any remaining stage. A source
health check that observes poison requires source reconciliation too.
While a backup retains the writer mutex, a new source publication cannot
intervene. After return a later writer can fail independently. Attribute
health to the owner at the time it is checked. An active transaction
released for reconciliation simply drops its own unsubmitted edits.
Normal owner admission applies if checking a working copy. See the
[outcome table](v3-public-sql-publication.md) for the application boundary.

## Bounds and verification

For B admitted main bytes, positive transfers of at most 256 KiB advance
by at most the remaining extent. The copy and exact check read 3B and write
B bytes in O(1 + ceil(B / 256 KiB)) transfers, plus fixed boundary work,
ordinary source checkpoint debt and preceding integrity verification.
Comparison uses two bounded half-windows totalling at most 256 KiB, independent
of B. Retain O(path bytes) namespace storage and at most one complete new
image plus one empty sidecar. No retry loop, cache growth or extra epoch
is admitted. An early failure adds at most one bounded prefix and fixed
cleanup. Exercise empty, deferred and alternating generations, short tails,
existing main and sidecar aliases, target transfer and synchronization
failures, read-back damage and independent reopen after further source edits.

The handoff costs one unlock and no additional I/O or retained images. The
writer still covers all B bytes, target barriers and cleanup. The exclusive
gate covers only audit admission and publication, name checks and mandatory
source settlement including boundary verification. I/O and reader admission remain subject
to scheduling and device delays. At a paused private write and a paused
target parent barrier, require an ordinary snapshot read to complete and
a concurrent publisher to wait. Repeat with read-back and installation
failures, checking the same source generation and the existing target rules.

In `tests/concurrent_writer_fault_tests.cpp` pause the private staging
synchronization. Require the ordinary reader to complete before resuming,
reject the destination barrier, then publish another source edit and
verify the complete successor in an independent backup. The installed
parent barrier interruption in `tests/paged_storage_tests.cpp` leaves
an uncertain target with an independently usable source.

## Interrupted source settlement before staging [I]

Given two acknowledged deferred records, open the target names only after
the source has completed its standard mandatory checkpoint. A cut at the
second home barrier returns definite I/O with both main anchors installed
and the entire WAL retained. A cut at the following WAL barrier returns
definite I/O with the current main unchanged and locally visible zero-length
WAL. Neither failure releases the pending checkpoint obligation. Both leave
the healthy source readable at the acknowledged successor and all three
target names absent. There is no new SQL generation or target authority.

Resubmit the same fresh target to the same owner. Observe the source WAL
retirement synchronization finish before the first private image write,
including the case where the visible WAL length was already zero. Compare
the copied pair to the independently encoded settled checkpoint, close and
reopen the new owner at that generation. The second request has the ordinary
single checkpoint and transfer bounds. No autonomous retry, new persistent
state or additional recovery branch is authorized. Transport cuts witness
ordering and visibility, independently of physical power-loss qualification.

## Injected destination space exhaustion

The `backup_no_space` witness in `tests/paged_storage_tests.cpp` uses the ordinary
V3 transport and a clean, independently encoded source larger than a transfer
window. The native fault build alone converts a refused operation to the
no-space diagnostic. Never fill the volume or change the source owner's quota.

| State and reached operation | Outcome before any retry | Guard for retry |
| --- | --- | --- |
| First stage write completed, next write refused for space | Definite I/O failure. No installed main, no target WAL and no remaining stage under ordinary cleanup. | Compare the source bytes and healthy descriptor. The same vacant name admits a fresh full transfer. |
| Staged image complete, target WAL synchronization or its parent barrier refused | Definite I/O failure. The empty sidecar and private main retire on ordinary unwinding. | Retry on the same healthy source and target names. |
| Main link installed, final directory synchronization refused | Indeterminate destination. Both installed members must survive and the private stage has retired. | Quarantine the installed pair. Require replacement refusal and retry at another vacant name. |
| Retry acknowledged | Source main and empty sidecar remain byte-exact. | Fresh opens recover the expected descriptor, exact extent and empty WAL on each completed pair. |

Use the native observer's original byte offsets and occurrence counts, requiring
the first completed stage window before refusing the next. Inspect all three
names and compare bytes before a retry. Each case charges the reached prefix
plus one ordinary full transfer and independent validation, O(B) time and
O(B) bounded fixture bytes for extent B. Space refusal at the empty sidecar
models a delayed storage diagnostic at a barrier. The observer does not
inject directory-entry creation errors or physical low-free-space conditions.

## Three lost publishers during target installation

Refine step 5 for one alternating, clean source. The witness
`backup_process_loss` in `tests/paged_storage_tests.cpp` uses three independent
child owners in succession. Stop the actual owner inside the selected barrier
or immediately after exclusive link installation. Only its supervising parent
may interrupt and reap it. Preserve the exact original pair and all residual
entries throughout.

| Last reached boundary | Observed state after process loss | Next authorized action |
| --- | --- | --- |
| First target, after synchronization of the sidecar parent, before main link | Full private stage and empty WAL, absent requested main. | Treat the names as occupied. Existing-only open cannot select the stage as the target. An ordinary backup retry must preserve both entries. |
| Second target, immediately after successful exclusive installation and before staging unlink | Full main and empty WAL. The stage and installed main are names for the same inode. The source and its WAL are separate. Publication is unacknowledged. | Quarantine all three names. Refuse replacement and a second backup using the surviving stage as its target. Preserve the alias, copy only the canonical pair to an isolated directory and check two existing-only opens there. |
| Third target, before synchronizing the main parent after installation | Full linked main and empty WAL, retired staging name, no publication acknowledgement. | Isolate this pair. Refuse replacement, verify the exact bytes and require two independent ordinary opens on this fixture. |
| Original source after each cut | Exact alternating slots and empty WAL, original descriptor still usable. | Continue only with a fourth, fresh name. Compare every member to the independent image and require distinct main inodes. |

The fault-only file owner exposes a one-shot, thread-local stop immediately
after disarming sidecar cleanup and before removing the stage. Its borrower
is a static no-throw function with no access to the file, catalog or name
authority. Consume the hook before invoking it. Normal owners contain no
such observer. An alias left behind by a crash is never a separate database
and cannot authorize a second WAL. Do not repair, remove or write through
either spelling of the uncertain image during this schedule. Independently
check the two copied members before ordinary restore admission. The schedule
changes no persistent format, barrier, cleanup or production outcome.

This schedule adds three bounded child lifetimes and at most five complete
fixture extents besides the source, counting linked aliases once. Charge
one extra linear copy and validation for the isolated restore witness.
Charge each reached transfer independently
under the preceding bounds. Rejections inspect a fixed number of names after
source verification. The transport fixture observes process-visible namespace
state without unwinding normal cleanup. It does not simulate loss of device
cache, directory ordering after power failure or an adversarial directory.
