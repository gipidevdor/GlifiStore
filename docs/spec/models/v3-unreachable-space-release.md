# V3 unreachable physical space release

- Status **[I]** design refinement for explicit native physical maintenance.
- Requirements `GFS-STORAGE-001`, `GFS-TX-001`, `GFS-V3-DURABLE-CREDITS-001` and `GFS-FINAL-PAGED-HTAP-001`.
- Decision [ADR 0108](../../adr/0108-v3-unreachable-space-release.md).
- Composition [page reclamation](v3-page-reclamation.md), [root retirement](v3-root-set-retirement.md), [file ownership](v3-file-root-ownership.md), [native I/O admission](native-io-admission.md) and [operational model](../operational-model-v1.md).

## State and authority

An explicit `release_unreachable_space` operation borrows the same serialized
writer and exclusive read gate as checked page reclamation. It returns the
number of absent page addresses successfully submitted for sparse deallocation.
Existing holes can be included in that count. Logical file extent, anchors,
RootSets, generations, catalog, Reserve permissions and row identities are
unchanged. Physical allocated blocks are a separately measured filesystem
property. The native filesystem owns allocation of zero-filled holes through
the locked descriptor; no storage engine state is inferred from holes.

The protected graph is the union of the exact selected current catalog graph
and the catalog graph of the other actual durable anchor when it differs.
Each graph uses its own checked `PageRef`, role, identity, extent and birth.
Independently verify both stored boundary records and the exact alternating
anchor relation if unequal. Preserve both roots, both predecessor witness
addresses and both checked Reserve sequences. Reject any unsupported allocator
ledger. A reader older than the current generation or any outstanding raw
page pin blocks the operation. Current readers remain safe because the entire
current graph is retained. Newly acquired file readers cannot race the operation.
All deferred and retained redo must first pass the established checkpoint;
verify the resulting physical WAL is empty and the main extent matches the
current anchor. After checkpoint, no WAL can depend on absent content.

Let `Q={healthy,settling,inspecting,certified,releasing,syncing,healthy}`.
The state includes the two checked anchors, both root records, current owner,
retention horizon, private reachability census, current absent run and completed
page count. There is no new persisted database field or wire encoding.

## Guarded transitions and outcomes

| Event | Guard and action | Outcome |
| --- | --- | --- |
| Request | Admit healthy native owner, existing current generation, maintenance extent limit and clear retention horizon. An empty database reports zero. | Rejection before maintenance effects. |
| Settle existing redo | Invoke the ordinary checked checkpoint under the same exclusive owner. Re-check empty native WAL, exact main extent, both anchor slots and current root agreement. | A reached checkpoint failure keeps its original outcome and retry/poison semantics. Stable publication after success. |
| Inspect | Verify current boundary, retained peer boundary if any, both Reserve sequences and predecessor address geometry. Independently visit both typed catalog graphs without cached graph evidence. Record every reached physical ID and separately protect roots, predecessor addresses and credits. | On any reached graph or census error no hole operation is admitted. Previously successful checkpoint effects remain. |
| Certified, read one private census band | Select maximal contiguous absent address runs in ascending order, clipping the last partial bitmap word. Use only a checked absence in the union. Retain at most the ordinary one-band bitmap. | Every yielded run is proved disjoint from both protected graphs. A scratch read failure after an earlier band retains any completed deallocations and returns the checked error. |
| First release | Detach cached raw pages and table reachability proofs before any native hole can change a dead physical address. Convert each inclusive run into a checked byte interval through existing page offsets. | No stale cache can later supply an erased page. |
| Release one run | Through the Darwin backend, request exact filesystem-block-aligned `F_PUNCHHOLE` on the range after existing offset admission. The native operation replaces the range with zeros while retaining logical file size. Unsupported native operation returns `unsupported`. Terminal I/O errors return their captured error. | Success accumulates the submitted page count; an error can leave any prefix of this release applied. No logical generation or permission changes. A healthy owner may retry by proving the graph again. |
| Complete nonempty release | Synchronize the main descriptor through the established full native sync. | On success all submitted runs have completed and the main sync succeeded. A sync failure returns its checked error and preserves the same committed logical state. Empty release needs no new main barrier. |
| Process loss | Checkpoint completed before any release, and every affected interval was absent from all durable anchor and live epoch graphs. An operation or subsequent sync may persist any subset of the released physical ranges. | Either retained bytes or sparse zeros at absent addresses are acceptable; ordinary V3 reopen and recovery remain unchanged. No allocation authority is granted by physical release. |

A native punch failure may be partially effective. This explicit maintenance
operation reports the failure and leaves the existing healthy logical generation
available; its physical effects can be retried after independent proof. It must
not poison a healthy owner merely because deallocation of excluded bytes or
its subsequent sync failed. The checkpoint's own indeterminate/poison contract
continues to apply. A future ordinary `reclaim_pages` can still certify a hole
as a Reserve by its existing exact absence proof and WAL, without reading the
unreachable preimage. This operation never consumes or publishes credits.

## Bounds and refinement obligations

For high-water `H` up to 67,108,864 page IDs and total recorded references `R`
up to 4,194,304 (including the fixed protection coordinates of both owners),
independent typed graph work is `O(R)` reads in the existing bounded tree shape.
The checked private census retains at most 16 windows and one band bitmap
plus the existing bounded staged scratch file. Scanning complement runs costs
`O(R + ceil(H/64) + U)`, where `U` is the number of maximal absent intervals
and `U <= min(H, R+1)` after clipping. Runs may be fragmented at a band boundary,
adding at most 15 intervals. Each interval is one native range request rather
than an individual page request; the same bounded number of interruptions may
retry through ordinary native progress rules. The successful submitted address
count is at most `H`. No run population is resident or persisted. Scratch
limits and native offset guard precede any use of derived home addresses.
The operation uses no parallel writer or second allocation authority.

The pure census complement is checked against exact small and fragmented
bitmaps, protection coordinates and final partial words/band boundaries.
Native witnesses exercise both roots' distinct content graphs, protected
Reserve/root/predecessor bytes, old retained readers and page pins, malformed
reached current or peer content, and failures at native deallocation and sync
boundaries. Check exact protected bytes, unchanged anchors/extent/catalog,
reopen, subsequent Reserve issue and reuse. A native APFS sample records
logical extent and attributed allocated blocks before and after the operation,
with elapsed time, process RSS and an exhaustive cell oracle.

Persistent generation-ordered retirement and reusable-range allocation remain
separate requirements. Sparse physical release alone does not lower logical
high-water, remove a durable graph witness, enable arbitrary reusable addresses,
or establish a physical-media power-loss qualification.

## Native refinement review

`Database::release_unreachable_space()` acquires `PagedWriteAccess`, checks
owner health again and borrows `File` until completion. The native operation
is explicit, synchronous and available only for file-backed V3 owners. A
closed database reports `closed`, a memory database `unsupported`, and a raw
pin or older retained SQL epoch `busy`. A healthy empty owner returns zero.
No generation publication, statement work charge, NULL handling, ordering or
SQL result changes. A row deleted before maintenance stays absent.

The native WAL descriptor must have zero length after checkpoint. Read both
main slots again, require a valid equal pair or the current parity and exact
alternate witnessed by the current RootSet. The current checked RootSet must
match the active owner and all current Reserve images are checked. The peer's
former credits might already have become ordinary target images. Mark each
such address without requiring its old Reserve preimage. Any retained peer
content reference still resolves through that peer's checked birth and cannot
name its own credits. The current owner and peer are walked using the original
bounded typed reader, with an independent complete read limit per traversal.
The union bitmap also charges both root addresses, both nonzero predecessor
addresses and all credits to its own shared reference cap. Thus time is
`O(R + ceil(H/64) + U)` where the scan visits each set bit once and carries a
single pending absent interval across band boundaries. It visits exactly the
maximal absent intervals. A reached quota, malformed graph or census write
failure prevents any native release. A failed later census band read can follow
already completed releases. Caller ownership and the same immutable root bind
all passes until return.

The Darwin request admits ownership and a nonempty representable interval
before dispatching the fault observer. `F_PUNCHHOLE` uses the exact byte
coordinates with zeroed flags. Unsupported filesystem operations reject,
other terminal errors retain their checked I/O outcome. No zero-write fallback
or extent enlargement is admissible. A failed physical call or later main
sync permits retry after a complete census. Failing an earlier checkpoint
uses the ordinary checkpoint result. `F_FULLFSYNC` remains the required final
main barrier after a successful nonempty release. The measured output is the
submitted page count, never an allocator authority or an allocated-block delta.

## Generation-paced checkpoint admission [I]

The public owner may request a positive interval N for explicit file checkpoints.
Zero disables automatic admission. Keep a volatile generation W under serialized
writer ownership, initially zero. W is a scheduling hint only. The durable
anchor pair remains the sole source of retirement and reachability evidence.

1. Settle deferred home and redo work first. Propagate its first failure and
   the existing poison outcome before considering sparse release. Commit-side
   retirement and close perform only their ordinary work.
2. With stable generation G, decline when N is zero, G is below W, or G minus
   W is smaller than N. This subtraction cannot wrap. After reopen W is zero
   so a mature file can recover missed work even without another mutation.
3. Otherwise run the same checked release with the checkpoint already settled.
   An older epoch or outstanding pin defers the attempt with checkpoint success
   and leaves W unchanged. Other checked failures are observable even when
   redo retirement has completed. They leave W unchanged for retry.
4. Only successful release (including zero eligible pages) assigns W = G.
   Explicit release ignores the interval and records the same success. On
   reopen or owner destruction discard W. No writer acknowledgement, credit,
   snapshot or wire field depends on W.

A declined attempt takes constant additional time and one owner word beyond
the configured interval. Each successful automatic traversal costs the full
two-root census above, at most once per N generation advances within an owner
after the first eligible call. Blocked attempts check participants before
walking either graph. Repeated I/O failures can incur a full census per retry.
The interval bounds frequency, not individual latency. The retirement state
is reconstructed from durable roots on demand. A persistent page history
would require separate format and recovery qualification.

Refine against the explicit release oracle with a pinned reader, an empty
file, a failed native range, retry at the same generation, a manual release,
duplicate and below-threshold checkpoints, and an independent reopen.

## Synchronized owner-local run receipts [D]

Let `A(G)` be the set of addresses in the exact checked complement at generation
`G`. Let `P` be the union of the ordered native range receipts retained by the
locked owner. A receipt
proves only a completed sparse request followed by a successful main full sync
and no subsequent home rewrite at that address. It carries no graph or reuse
authority. An automatic request first performs every current admission, both
independent typed walks and all complement checks. Only the native submission
set changes to `A(G) minus P`. Explicit maintenance always submits the entire
`A(G)` and returns the ordinary count including prior holes. It never uses the
receipts to omit work, even at the same generation. The original API failure,
quota, checkpoint and zero-input order remains authoritative.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| New owner or recovery | Start without receipts. The default-disabled profile never creates a receipt window. | A mature reopened owner certifies every range again. |
| Healthy automatic admission at a due generation | Check the same stable pair, active participants, empty WAL, exact extent and uncached typed union. Read absent runs in ascending order, intersect each with immutable prior receipts and submit the ascending maximal differences. Never use a receipt to authorize absence. | Every submitted address satisfies the current proof and lies outside the retained receipts. A covered address requires no second native operation. |
| Successful automatic or explicit census | Either no interval was submitted or every actual submission and the full main barrier succeeded. Retain at most one page of ordered disjoint interval coordinates from this checked complement, then advance the existing scheduling watermark. | Any trimmed interval, absent optional allocation or later owner restart costs only a conservative repeat request. If all eligible intervals were already covered, omit only the redundant barrier. |
| Failed census, punch or sync | Discard the private successor receipts. Keep the prior synced evidence and leave the watermark unchanged. | A fresh retry recertifies and issues every still uncertified range, including any previously partial or unsynchronized effects. |
| Adopt a published successor | Every frame with `id <= base.high_water` entered the checked ordered reuse list, including Reserve publication. If any reused ID intersects a receipt, discard the entire old proof before adoption. Discard likewise on an unrelated identity, skipped or reversed generation, or a shorter high-water boundary. Fresh IDs exceed all receipt coordinates. | The writer's old receipts can only refer to unchanged native addresses. A failed armed writer cannot call maintenance before reopen, which discards all hints. |

Writer adoption covers the complete home transfer authority. Every synchronized
fresh append lies beyond the proved extent. A physically reused historical
coordinate must have been bound by the ordered frame locator. Deferred home
acknowledgement records those same coordinates before publication, and its
actual checkpoint settles without a new generation or new page selection.
No other healthy owner may modify the locked file. The ordinary generation and
role checks independently prevent unauthorized allocation. An allocator ledger,
a poisoned writer or a reached malformed graph retains its original rejection.
A raw reader outside the authority contract supplies no lifetime guarantee.
An unsupported backend cannot create a receipt. A receipt gives no evidence
about filesystem clones, snapshots, media allocation or the validity of any
catalog edge. The exclusive owner retains it only until checked invalidation,
reopen, or a completed replacement census.

Use half-open page intervals `[f,e)`, with `1 <= f < e <= H + 1` supplied by
the admitted census. All observed coordinates fit the admitted page cap.
Clipping a gap against ordered receipts emits its exact ascending difference,
carrying a single monotone receipt cursor between gaps. If a retained run covers
a gap's end the cursor stays until its final overlap. Distinct emitted runs are
bounded by `U + P` with `U` certified absent runs and `P` retained runs. A new
proof is optional private scratch. Retain at most `P <= 16 KiB / sizeof(run)`
with one old and one tentative window during release, and no resident growth
with high-water or generation count. A failed optional allocation still admits
the ordinary route and diagnostics. Added census work is `O(U + P)`. Adoption
checks `M` sorted old image IDs against disjoint receipt ends in
`O(M log(P + 1))` worst-case comparisons and constant scratch, with no scan
of file bytes. A default or empty receipt owner has constant overhead. Native
void-range and barrier effects remain bounded by the submitted difference.

Exercise duplicate settled generations, a fresh root that coalesces two
absent intervals, a fully certified later interval with zero new native work,
explicit controls, a failed range or barrier followed by fresh proof and retry,
reopen, and a Reserve write that changes the bytes of a previously released
address before it dies again. A retained old epoch and raw pin still defer the
owner. Check each main interval, surviving bytes, exact SQL state, caller error
and count, including fallback on unsupported filesystems. Performance evidence
must distinguish complete census cost from native range and synchronization
cost. Physical filesystem and power-loss qualification stay separate.
