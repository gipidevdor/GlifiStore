# Reuse of the immediately previous V3 RootSet

- Status **[I]** for the wire, file owner and qualified RootSet transition
- Requirements `GFS-FINAL-PAGED-HTAP-001` and `GFS-TX-001`
- Decision [ADR 0057](../../adr/0057-v3-root-set-retirement.md)
- Composition [V3 file](v3-file-foundation.md), [root ownership](v3-file-root-ownership.md)
  and [the final page ownership model](final-paged-htap.md)

## Authority and state

A healthy, exclusively open V3 file owns its selected anchor, RootSet, redo
sidecar, cache and optional bounded epoch registry. Calls that inspect or
modify the owner are serialized with registration and page pin acquisition.
A prepared SQL commit borrows the authority while forming its private images.
Its only new claim is the optional qualified reference `(id, g + 1)` for the
next RootSet at an existing address. Requests made for an epoch after this
admission can retain only the currently published generation.
For an [admitted durable transport window](v3-durable-read-overlap.md), the
writer additionally checks the retired predecessor envelope before allowing
shared SELECTs to overlap the physical installation. The existing horizon
and raw-pin guards remain authoritative.

Let `g` be the selected generation and `A_g` its exact anchor. A positive
RootSet may record a predecessor `P`. The unique creation transition for
`P` copies `A_(g-1).root` into the encoded successor. Decoding bounds both
coordinates and verifies the preceding birth and distinct address. Direct
content roots and Reserve credits cannot use that address. Each reachable
descendant is required to match its typed content role at the exact
incarnation. RootSet is not a content role and no descendant traversal follows
a predecessor. A snapshot can request only its own RootSet under that page
role. The witness confers a claim for a RootSet image only.

Legacy roots have no predecessor field and have no claim through this rule.
Generation zero has no physical RootSet. A null witness uses the original
body length. A nonnull witness adds one 16-byte qualified reference after
the Reserve IDs. The RootSet checksum covers it. This checksum is an
integrity check, without cryptographic or hostile-writer authentication.

## Guarded transitions and outcomes

| State and event | Guard and action | Successor and outcome |
| --- | --- | --- |
| Healthy, plan | The witness is nonnull, the next generation is representable, no live epoch is at or below `P.birth`, and the page-pin count is zero. | Private claim of `P.id`. If a guard fails, prepare the ordinary tail RootSet. |
| Preparing, authorize reused destination | The target RootSet is framed at `P.id`, with the successor birth, the non-RootSet reused destinations are admitted by Reserve credits, the target predecessor equals the base root and the live-owner guards still hold. | Prepared. Invalid coordinates or metadata reject before WAL arm. A live owner blocks reuse with `busy` before arm. |
| Prepared, arm a commit | The existing WAL size, extent, staged-image, ordered-frame, role and generation checks already hold. | The existing armed commit state and failure rules apply. |
| Install and publish | A complete WAL has been synchronized. The mode-specific anchor pair is installed and synchronized before WAL retirement. Alternating installation preserves the exact base anchor and mirrored installation writes both target anchors. | Publish only the new root and evict reused addresses from the cache. An I/O error after arm is indeterminate. |
| Opening, stable or incomplete WAL | The existing stable boundary checks hold. A nonnull predecessor still decodes as the exact previous RootSet and its historical extent is within the selected extent. Alternating mode also verifies the exact persisted predecessor extent and mode, and any unequal anchor peer must match that descriptor. | Open the selected generation. A predecessor read or shape failure preserves an incomplete WAL and rejects open. |
| Opening, complete WAL | The existing complete-WAL checks hold. Read the base RootSet from main. The predecessor addressed as the target RootSet may still have its old envelope, the target incarnation, or a torn image. Any other valid envelope is inconsistent. A predecessor not being replaced must be intact. Verify the target witness against the exact base anchor. | Replay the one admitted RootSet address and the ordinary checked frames. Failures during validation preserve both files. |

The base RootSet address is never overwritten by the successor, including
when the successor reuses a predecessor address. This keeps the base
allocation evidence readable after partial installation and after either
anchor has moved. The complete WAL, its checked base witness and the
preserved base page are the authority to repair a torn image. Reopen has
no surviving participants from the old exclusive owner. Rejection and
cleanup of incomplete WAL follow the existing publication protocol.

## Bounds and refinement obligations

Candidate selection scans at most the configured epoch capacity, bounded
at 4096. The pin-count check and private RootSet claim use constant work
and space. In addition to ordinary ordered frame admission, credit
validation filters at most one old address from at most 256 reused
destinations. An admitted reuse avoids one 16 KiB extent extension and
still writes one complete RootSet after-image. Stable open or complete redo
checks at most one additional 16 KiB predecessor image. No graph scan,
retry, dynamic index, or extra participant is introduced by this rule.

Witnesses must cover old bytes, invalid coordinates, exact predecessor and
target envelope checks, live epoch and page pin fallback, untouched base
bytes, the same address with a different birth, the pair of anchor
publication boundaries and rejected redo with preserved bytes. The exact
first failing input and successful SQL results remain separate witnesses.
Power-loss qualification and safe reachability for general content, ledger
nodes, shared blocks and abandoned older RootSets are open obligations.
