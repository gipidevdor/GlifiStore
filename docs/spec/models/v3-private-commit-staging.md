# V3 private commit staging

- Requirements GFS-FINAL-PAGED-HTAP-001 and GFS-TX-001.
- Decision [ADR 0056](../../adr/0056-v3-private-commit-staging.md).
- Composition [V3 file root ownership](v3-file-root-ownership.md).

The private owner admits a quota of whole fixed-size pages within the native
file offset range. Only the owner holds the scratch descriptor. Its inode is
created exclusively with owner-only permissions and close-on-exec, and is
unlinked before the owner can receive page bytes. The kernel reclaims the
extent when ownership ends, including process exit. One caller serializes
staging and commit. The scratch bytes use the existing checked page codec.

| State and guard | Transition | Outcome |
| --- | --- | --- |
| No scratch owner and admitted quota | Create and unlink a private scratch inode. | Empty scratch or a preparation error. |
| Open owner with remaining quota | Write one complete image at the admitted append position. | The logical size advances only after successful transfer. A retry or replacement rewrites the same position after partial transfer. |
| Empty unpublished promotion owner and admitted contiguous resident prefix | Borrow the exact complete page sequence and transfer its contiguous bytes once. | Acknowledge the entire prefix only on success. A partial failure changes no visible ordinal; a retry overwrites the same range or the caller discards the new owner. |
| Open owner with remaining quota and no prefix | Retain one late-prepared prefix image under the same quota. | The prefix is read before the stored tail without moving disk pages. Placement remains subject to ordinary WAL admission. |
| Open owner at quota, or moved-from owner | Reject further appends before transfer. | Size is preserved. |
| Healthy durable owner and immutable source | Admit the successor, extent, ordered targets, Reserve transitions and boundary; acquire the next epoch when required. | Rejection leaves the durable main and WAL untouched. |
| Prepared successor | Arm the durable WAL. Stream frame prefixes and images in order, and write and synchronize the footer. | After this transition errors surface as indeterminate. An incomplete WAL follows the ordinary recovery rules. |
| Synchronized WAL | Install after-images and both anchors, then retire the WAL. | Publish only the already verified successor epoch. |

The staging source provides immutable images for the entire synchronous
commit. Validation visits the same images in the same order as the borrowed
source. It borrows one bounded transfer window at a time, before inspecting
any image in that window. If a grouped read fails, exact reads resolve the
first reached image or transfer failure in ordinal order. If every exact
read and inspection succeeds, the original transfer failure is preserved.
The same rule applies to WAL reads during installation, including after any
earlier completed main-file write. A borrowed window is released before
the next transfer. Both source routes use the same prefix encoder, CRC fold
and footer encoder.

The staged route installs the exact durable WAL via the recovery frame
reader. The installation destination for each ordinal comes from the
admitted reused prefix and complete fresh tail. A decoded frame must match
that address before its after-image can be written. Main-file writes still
follow the physical order and happen after verification of the corresponding
frame. An installation failure may leave a written prefix and retains the
armed WAL. Retry after an indeterminate outcome requires recovery first;
the successor check then rejects a stale target.

For `F` frames of `P` bytes, staging retains `O(FP)` private disk bytes, a
fixed transfer window and at most one prefix page in memory. Validation and durable
transfer each read `O(FP)` staging bytes. Installation uses the durable WAL
for a third `O(FP)` read. In a healthy stage or replay, reading windows of
`B` frames needs `O(ceil(F/B))` positional transfers plus the exact root
reads. A failed ordinary transfer can add at most one window of exact reads.
The larger staged transport uses the previous-sized fallback windows in the
[bulk transfer model](v3-bulk-commit-transfer.md#larger-staged-transport-window).
Logical work and physical write sizes remain linear, including an
unsuccessful attempt that reaches the final frame. The bounded
Reserve prefix and the catalog boundary retain their existing caps. The
borrowed memory route retains its original vectorized contiguous writes.
The SQL catalog writer promotes its admitted memory prefix at 256 after-images,
equivalent to 4 MiB of pages. Its plan continues to charge every WAL frame,
including a reused RootSet placed before the fresh tail.

Promotion borrows already encoded resident images before installing the new
scratch owner. The caller retains the original prefix until the complete
transfer is acknowledged, then releases it. Native partial progress does not
change the caller's prior admitted page count. The cap applies to the actual
resident size even if the native vector reports extra capacity. A known
admitted lower bound can reserve the bounded prefix in advance through the
ordinary optional allocation, with ordinary growth on an allocation failure.
This changes no page encoding or semantic admission order. It replaces 256
positional writes with one contiguous transfer and retains at most the
existing prefix and transfer scratch during the synchronous promotion.

Verify exact bytes after equivalent in-memory and staged commits across a
transfer window, quota rejection and first invalid image precedence, staged
append retry after a cut, and canonical WAL recovery after an installation
failure.
