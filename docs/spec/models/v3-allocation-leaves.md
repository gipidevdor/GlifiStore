# V3 allocation leaves and private page claims [I]

This profile refines the [v3 allocation partition](final-paged-htap.md#rootset-and-allocation-closure)
under GFS-FINAL-PAGED-HTAP-001. It fixes the initial leaf body layouts for
reusable ranges and individually retired pages. Tree branches and subtree
retirement have separate refinement obligations. The append-only file owner
keeps its existing write admission until recovery can verify reuse permissions.

## States and guards

`Q = {Input, Envelope, Body, Partition, Planning, Ready, Rejected}` with
`Q0 = {Input}`. Modes are encode, decode, private allocation planning and
private reclamation planning. Data
include the admitted anchor, the expected page reference, immutable input
spans, an output made in private storage and explicit main/page and frame
budgets. Callers keep borrowed inputs stable throughout a synchronous call.
Returned page images, records and plans own their outputs. No operation
mutates a file, admits an I/O operation or registers a reader epoch.

| From and guard | Action and result |
| --- | --- |
| Decode `Input`, exact page image | Verify envelope checksum, role, identity, exact reference and inclusion within the anchor epoch and extent. Advance to `Body`. |
| Decode `Body`, exact leaf header and admitted count | Read records in wire order and validate all ranges or retirement entries. Return an independent vector in `Ready`. Invalid data returns `corruption`. |
| Encode `Input`, in-scope reference and canonical nonempty records | Write the exact little-endian body and apply the existing envelope codec. Return `Ready`. Invalid input returns `invalid_argument` and excess entries return `limit`. |
| Plan `Input`, admissible base root and nonzero request | Check the root descriptor and leaf shapes, then check disjointness among reusable ranges, pending retirement, credits and the currently named root pages. Advance to `Partition`. |
| Plan `Partition`, valid successor and sufficient quotas | Claim distinct addresses in credit, reusable and contiguous-tail order. Return the target generation, high water, compact claims and residual sources. Failure returns `limit` for exhausted quotas or `invalid_argument` for an invalid input partition. |
| Reclaim `Partition`, exact drained references and coherent horizons | Take the minimum of the current epoch, oldest retained reader, durable anchor floor and oldest redo dependency. Select only drained entries whose retirement generation is no later than that horizon, under the caller page budget. Return a proposed successor partition with canonical merged reusable ranges and its remaining retirement entries. Empty selection keeps the base generation. |
| Reclaim `Partition`, invalid witness or excessive successor ledger | Reject an out-of-order, duplicate or wrong-incarnation drain witness with `invalid_argument`. Reject generation or leaf-capacity exhaustion with `limit`. Discard the private candidate. |
| Any allocating transition, allocation failure | Discard private output and return `limit`. Constructing an error diagnostic retains the ordinary exceptional boundary. |

## Leaf representation

The v3 envelope supplies kind (`reusable` or `retirement`), identity, `PageRef`
and CRC32C. The first eight payload bytes contain `u16 codec_version = 1`,
`u16 level = 0`, `u16 entries`, then `u16 reserved = 0`. Count is positive and
the body has exactly `8 + entries × entry_size` bytes. A null RootSet tree
reference represents an empty collection. All numeric payload fields are
unsigned little-endian.

| Role | Record fields in order | Size |
| --- | --- | ---: |
| Reusable | Inclusive first page ID, inclusive last page ID | 16 bytes |
| Retirement | Page ID, birth generation, first generation that excludes the page | 24 bytes |

Reusable entries are positive, ordered, disjoint and nonadjacent. Canonical
writers join adjacent reusable intervals. Each end lies within the admitted
high water. An allocation leaf cannot offer its own address to the allocator.
Retirement entries are strictly ordered by positive physical ID
within high water. A retired incarnation has positive birth strictly before
its retirement generation, which is at most the leaf's birth. This profile
represents individual displaced pages. A subtree cursor needs an explicit role
extension and its own restart proof.

## Invariants and refinement

The plan consumes only addresses in the supplied base credits, reusable
ranges or initialized contiguous extension. A pending retirement contributes
no available space. The writer must prove the supplied ledger is the checked
base allocator and excludes every transitively reachable current page before
using a claim to authorize persistence. Snapshot epoch, pin and I/O drainage
must be checked by the separate durable reclamation transition before an
address appears in a *later* base reusable tree.

The caller holds the writer authority and obtains the precise root, anchor,
redo and physical drainage witnesses. The pure reclamation planner checks the
shape of these witnesses and the exact retired incarnation. It issues no
direct reuse permission. The proposed reusable ranges may become a future
allocation source only after the successor metadata is durably published.
The reclaim result carries only the direct-entry transitions and still needs
closure to account for the replacement metadata pages themselves.

Planning admits a one-leaf source per role and does not expand ranges into
individual page objects. The maximum number of claims is the admitted
credits plus reusable intervals plus one tail range. The requested page
count fits the WAL quota, including allocator, metadata and data pages
preassigned by the caller. Initial zero generation has no credits, roots or
available ranges. A plan returns only private claims and unconsumed sources.
Writing tree nodes and submitting checked after-images belong to the separate
closure and commit transition. Caller mutation during a read or plan is
outside the borrowing contract.

### Ordered partition reconciliation

The `Partition` transition first validates the reusable intervals and retired
identifiers in their original order. Only admitted ordered spans participate
in the disjointness check. At each retired identifier advance the reusable
cursor past earlier interval ends and the credit cursor past earlier
identifiers. The remaining earliest interval and credit, together with the
fixed root identifiers, determine whether this retirement overlaps an available
or live page. The fixed-root and credit checks against reusable intervals
keep their earlier priority. The sorted credit precheck uses its own
monotone reusable cursor.

After partition and horizon admission, `Planning` checks drain witnesses in
encounter order. A non-increasing identifier rejects without advancing the
retirement cursor. For an increasing identifier, advance past retired IDs
strictly below it and require the exact matching incarnation. The cursor
never skips a possible match for a later admitted witness. Every witness is
validated even when the release budget is exhausted. An eligible identifier
can enter the private release list only once. The result merges this ordered
list into the reusable intervals and omits the same identifiers from the
remaining retirement vector using a monotone cursor.

For `U` reusable intervals, `R` retirement entries, `D` drain witnesses
and `C` credits, reconciliation uses `O(U + R + D + C)` work for nonempty
inputs. Four fixed root checks perform at most
`O(log(U+1))` comparisons once. The credit count retains its fixed root-set limit.
The cursors use constant space. Released identifiers and returned vectors
remain bounded by the original admission and output sizes. The canonical
partition, horizon, budget, outcome precedence and ownership contract are
unchanged. Check interleaved interval endpoints and retired IDs, sparse drain
selection, malformed later witnesses after the budget fills, and canonical
adjacent release coalescing.

Verify independent byte layouts, exact extent and envelope binding, rejection
of invalid ordering and cross-role overlap, partially consumed ranges, empty
base, tail exhaustion, WAL frame refusal and generation exhaustion. Test old
readers and WAL dependency floors independently, drainage at the exact
incarnation, canonical coalescing, a bounded maintenance batch and retry. Require
reference-equivalent bytes and retained native evidence before wiring a reuse
plan into the durable owner.
