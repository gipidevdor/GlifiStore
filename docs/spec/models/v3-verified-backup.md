# V3 verified physical backup

This refinement of [file ownership](v3-file-root-ownership.md) and
[current content verification](v3-current-content-verification.md) copies
a single verified V3 owner with the same identity and page incarnations.
There is no new encoding, publication authority or recovery mode.

## States and guards

The caller retains exclusive writer and file authority and has just admitted
the physical and logical current catalog on this owner. The caller controls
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
3. Exclusively create and lock a private sibling. Copy the full checked extent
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
