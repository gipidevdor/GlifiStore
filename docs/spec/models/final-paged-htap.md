# Transactional page ownership for the final HTAP storage

- Status **[P]** for the complete paged ownership and execution target. The current [V3 file foundation](v3-file-foundation.md) serves SQL through the [public publication model](v3-public-sql-publication.md).
- Requirement `GFS-FINAL-PAGED-HTAP-001`
- Decision [ADR 0024](../../adr/0024-final-paged-htap.md)
- Composition [operational modelling](../operational-model-v1.md), [storage v3](../storage-v3.md) and [SQL/HTAP integration](../final-htap-integration.md)

## Authority, state and data

One exclusively open database owner holds the current catalog, the page cache and one
writer. The writer uses the existing serialized commit architecture and one redo WAL.
Pages are 16 KiB in the v3 layout. Copy-on-write applies to every content page reachable
from a committed root, including catalog, free-space and retirement metadata. The outer
anchors are fixed publication locations. A transaction reads its pinned catalog root, so
it never uses those locations for snapshot traversal.

Let `M = (Q,D,Σ,→,Q0,Inv,Out)` as in the [operational
model](../operational-model-v1.md). The owner starts at `Opening`. Successful binding
yields `Healthy(g)`. The writer enters `Preparing` then `Armed`, `WalDurable`,
`Installing`, `RetiringWal` and `Publishing`. A returned failure after arm yields
`Indeterminate`. Reconciliation constructs a new owner using `Opening`. A transaction
starts at `ActiveRead(g)` and enters `ActiveWrite(g)` after a successful private
statement that creates writes. Discard, acknowledged commit or conflict leads to
`Terminal`. Persistence (`Memory`, `V3File`), dependency validation (`Table`, later
`Point`) and physical ROW/COLUMN/HYBRID intent are orthogonal modes. File transitions
below apply in `V3File`. Memory publication uses the same immutable visibility event and
omits file operations.

The writer mutex orders the committed generation, the allocation authority, I/O and
publication. Data include current `RootSet`, an epoch registry, separately bounded page
pins and in-flight faults, private transaction changes, physical reservations, private
after-images and a prepared publication owner. Checks and error outcomes use the
existing `Result<T>` boundary. Pre-arm admission includes resource limits and
generation, extent and offset arithmetic. Termination of a logical transaction releases
its owner and root pin; borrowed page views have their own retained owners.

## RootSet and allocation closure

The generation-zero root is synthetic. Its catalog, free-space and retirement trees are
empty, its high-water page ID is zero and the outer anchor carries a null root
reference. Every committed positive generation has one immutable `RootSet` page born in
that generation. It holds descriptors for the catalog, disjoint reusable page ranges and
pending retirement work, plus ordered unused allocator reservations. An empty tree has a
null `PageRef`. Each nonempty descriptor identifies a typed root below or at the
high-water bound. Generation and high-water agree with the outer anchor.

The kind-1 page body uses the following little-endian encoding. The [v3 page
envelope](../storage-v3.md) supplies page identity, incarnation, type and checksum. A
`PageRef` is two `u64` values (`id`, `birth`); `(0,0)` is the null representation.

| Body offset | Bytes | Field |
| --- | ---: | --- |
| 0 | 8 | Generation, equal to the page birth and anchor generation |
| 8 | 8 | Inclusive high-water page ID |
| 16 | 16 | Catalog `PageRef` |
| 32 | 16 | Reusable-space tree `PageRef` |
| 48 | 16 | Pending-retirement tree `PageRef` |
| 64 | 2 | Reservation count `n`, bounded to 256 |
| 66 | 6 | Reserved zero |
| 72 | `8 × n` | Strictly increasing positive reserved page IDs, each within high water |
| `72 + 8 × n` | 0 or 16 | Optional immediately preceding RootSet reference |

The body length is exactly `72 + 8 × n` without the predecessor and `88 + 8 × n`
with it. The [RootSet retirement profile](v3-root-set-retirement.md) defines the
independent admission and reuse of that address. The current allocator treats the credit IDs as
writer permissions. Readers follow typed content references, which exclude these
reservations. A new tail reservation still receives a fully framed `Reserve` page image.
Only the current writer can consume a carried reservation. It assigns the target
generation as the new birth when materializing its content. The source incarnation, if
any, remains unable to serve a new reference with that birth.

The planned allocation partition assigns each admitted page ID to current
content, reusable space, pending retirement, the current reserves or the
single predecessor RootSet address. The shared parts of content graphs
belong to earlier generations of the same logical owner and remain immutable.
These roles are disjoint. Extending an extent admits initialized images for
every new page. General retirement makes an address available only after
the maintenance commit. Predecessor RootSet reuse follows its dedicated
epoch and redo rules. Source reservations and free or tail addresses selected
under the mutex are private claims until commit.
Rejection drops the claims; an armed result relies on WAL reconciliation.

Before encoding final allocator nodes, the writer preassigns distinct IDs for all
candidate data pages, the `RootSet`, and the touched allocator and retirement nodes. It
uses current reserved IDs or selects from current reusable ranges and a checked
contiguous tail within its quota. It computes an allocation and retirement plan
including the allocator nodes displaced by its own copy-on-write. Plans charge path
traversals, shape changes and retries against finite planning and WAL frame budgets.
Closure requires that every final node and its checked image have an assigned ID, all
referenced addresses exist in the source or candidate, every private claim appear in the
final allocation partition, and all unconsumed reservations fit the bounded ordered
reserve list. The allocator serializer consumes preassigned destinations and performs no
recursive allocation from the tree it is writing. Unused reserved IDs remain excluded
from reusable ranges in the published target. If closure or the reserve limit fails,
prepare returns `limit` before arm.

## Snapshot acquisition and the integrated cache

The owner registers each root epoch before it can become visible. A live current owner,
a prepared token participating in publication, a retired acquisition node or any
retained snapshot can keep that epoch registered. Unregister only after the last such
owner is released, including a racing acquisition protected by the publication
handshake. A successful `begin` acquires a strong owner for one immutable root and
checks owner health around acquisition. It can pin an older committed root during a
writer's I/O. Acquisition uses its bounded slots and validation attempts independently
of the commit mutex. The writer performs bounded collection of hazard-free retired
acquisition nodes before reserving an epoch or computing the retirement floor. A
separate finite bound on retained root epochs is enforced before arm. Acquisition-slot
or epoch exhaustion gives `busy` and leaves existing readers in place.

The cache is a bounded owner-local index keyed by `(database identity, page ID, birth)`.
A pin keeps its frame and the root or private owner that admitted the reference alive. A
traversal checks that the reference belongs to the authorizing extent and epoch before
fetching it. Cache hits check the requested role against the checked frame. On misses,
file reads reserve a bounded load slot and frame before starting I/O, release cache
control locks during the transfer, and check the page checksum, page ID, birth, bounds
and expected type before making the frame `Ready`. Failure discards the candidate frame.
Cases of a known `corruption` or I/O error propagate to the operation. A later read can
detect a bad descendant after clean lazy open. The explicit scrub path checks the
complete reachable graph and allocator partition.

Committed cache frames are immutable. Unpinned ready frames can be dropped without a
storage write. Writer after-images are separately owned and never become dirty committed
cache frames. A query with exhausted pins or loads receives `busy`. Page, cache,
after-image and statement budgets use checked limits. Before reassigning a physical
address, the writer checks pin and I/O drain and drops obsolete entries for that address
from the cache index. A recreated page has a different incarnation, so it cannot serve a
stale reference.

Reservation, writer staging and ownership bookkeeping take short registry or frame
locks. The writer may consult registry state while holding the commit mutex. Registry
and cache critical sections are disjoint. Snapshot release never takes the commit mutex,
and a cache operation already holds the authorizing root owner before taking a frame.
Cache paths release locks before allocation that may block, I/O, callbacks or owner
destruction. Reclamation skips ineligible pages. When pin or root exhaustion prevents a
plan, the writer returns a checked failure without waiting for those owners to drain
under the commit mutex. Retention, allocation, cache, VFS and query operations have
their own progress assumptions and bounds.

## Statement visibility and dependency checks

A transaction evaluates the pinned catalog plus its own private statement overlay.
Changes retain logical `TableId`, `RowId` and version witnesses, with physical page
addresses derived within a plan. An unsuccessful statement leaves earlier private
changes in place and may retain conservative dependency observations. Public results
keep their owning-value contract. Query workers consume bounded immutable views of the
same root or private overlay under the statement lifetime.

The paged cutover preserves table existence, schema and logical revision checks.
Independently prepared writers can rebase disjoint table changes on the latest root
under the writer mutex. The optional later point refinement records an exact `(TableId,
RowId, logical version)` for a found row and an absence witness for a missing primary
key. Recheck these dependencies and uniqueness against current indexes before installing
the candidate. Scans, grouping, range predicates and any dependency without a validated
point proof retain table logical revision checks. DDL validates catalog name bindings
and schema identity. Superseded physical addresses from an old root cannot be used as
update authority. The writer resolves stable row identities against the latest admitted
root and privately rebuilds changed paths. A conflict terminates the writer as in the
current engine.

The implemented [exact-hit validation refinement](v3-row-version-validation.md)
permits bounded unchanged-key replacements only after all prior table observations
qualify. Checked absence and arbitrary predicate witnesses remain refinement obligations.
The [logical table revision](v3-logical-table-revisions.md) encoding preserves logical
revisions through checked pure placement changes, within the admitted owner contract.
The [bounded group commit](v3-bounded-group-commit.md) refinement coalesces
overlapping disjoint exact-hit transactions into one physical successor.

Physical-only consolidation preserves logical row and table revisions and advances the
layout and root generation. It validates the planned input identities/version witnesses
at commit and publishes segment, row-directory and index changes together. Older roots
remain traversable. These rules provide snapshot visibility plus the stated conservative
writer checks. A serializability claim needs an additional proof over the admitted
dependency model.

## Retirement and reuse

A page enters the persisted retirement ledger at the first committed generation `r`
whose content graph omits it. Copy-on-write planning produces the exact old-minus-target
reachability obligations for displaced pages. Wholesale retirement can record an
exclusively owned subtree and bounded traversal work for later commits. A shared
surviving subtree stays live. The reclamation cursor processes a retired subtree in
postorder and retains pending ancestors until their children are consumed. Each
maintenance commit records the new cursor and newly reusable ranges together. Restart
resumes at unprocessed edges, so completed child addresses cannot be traversed after
reuse. Retirement ledger nodes are content pages. Their pending work names retired
incarnations for the current maintenance writer, independently of catalog reachability.

Reuse requires that the minimum of the current generation, every registered live root
epoch, both valid anchor generations and all generations protected by the WAL be at
least `r`. An empty registry/WAL contributes no additional minimum. Current content,
surviving anchors and the complete redo dependency remain protected. Physical pins and
in-flight I/O for the retired incarnation must have drained. Epoch registration precedes
visibility, so a concurrent acquisition can only retain an already registered epoch
through its strong owner. The commit mutex prevents another writer or recovery from
advancing the authority during allocation. Reclamation changes the durable allocation
partition before that ID becomes a source for a subsequent plan. The next use gets the
new generation as its birth. On reopen, prior process pins have ended, and pending
retirement remains eligible only for bounded later writer work under the durable guards.

Long-lived snapshots can delay freeing enough pages to meet an allocation request. A
quota or plan with insufficient admissible addresses returns `limit`; pin and
acquisition contention returns `busy`. In either event callers can release their
resources and retry subject to normal health/conflict checks. Background reclamation has
no progress guarantee while the retention horizon is held or maintenance has no budget.

## Persistence and recovery transitions

The admitted native [alternating durable anchors](v3-alternating-durable-anchors.md)
model specifies the exact mode-specific anchor pair, predecessor witness and
repair ordering. Its narrowly admitted predecessor RootSet reuse is governed
by [RootSet retirement](v3-root-set-retirement.md).

| Source and event | Guard and effect | Destination and outcome |
| --- | --- | --- |
| `Healthy(g)`, write request | Check health, dependencies, next generation and all limits. Freeze a private target and close the full plan. Allocate the publication owner before starting file mutation. | `Preparing`; rejection releases temporary resources and retains the current committed state. |
| `Preparing`, arm | The admitted healthy anchor pair selects `g` and WAL is empty. Check root, bytes, ordered distinct frames, bounds and allocation permissions. Establish the armed state before the first WAL mutation. | `Armed`; known admission error precedes arm. |
| `Armed`, redo write | Write the header, sorted full after-images and matching footer, then synchronize WAL. | `WalDurable` on successful sync. |
| `WalDurable`, install | Apply frames to private destinations admitted from the reusable set, safe reserves or new tail. Write the target anchor and synchronize main. A mirrored successor also writes and synchronizes the peer. An alternating successor uses its canonical parity slot and retains the exact base anchor. Preserve an exact base or target recovery binding throughout. | `RetiringWal`. |
| `RetiringWal`, acknowledge storage | The durable anchor pair selects the target by its admitted mode. Empty and synchronize WAL. | `Publishing`. |
| Optional installed-redo refinement | A bounded checked consecutive WAL prefix is fully synchronized, and its newest target after-images and alternating parity anchor are fully installed and synchronized. Admit capacity before arm and defer installed-prefix retirement. Checkpoint requires successful retirement synchronization before later reuse. | `Publishing` followed by an installed prefix under the [retained redo model](v3-retained-redo-prefix.md). |
| Optional sealed-tail refinement | Admit a checked large fresh tail. Synchronize its intent, install and synchronize the complete tail, synchronize the complete seal, then install and synchronize the parity anchor and retire the WAL. | `Publishing` under the [sealed tail intent model](v3-tail-intent.md). |
| Optional COW intent refinement | Synchronize a checked metadata-only intent, write a wholly fresh admitted tail and successor anchor, synchronize main, then retire and synchronize WAL. | `Publishing` under [COW intent](v3-cow-intent.md). |
| `Publishing`, publish | Transfer the prepared root without allocation or further file I/O. Publish with the existing immutable acquisition contract and release the writer's private ownership. | `Healthy(g+1)` and `ok()`. |
| Any armed phase, returned failure | Retain disk bytes under the WAL contract, mark the owner indeterminate and terminate this writer. Operations observing poison return `indeterminate`. | `Indeterminate`; reopen is required for reconciliation. |
| `Opening`, clean or admitted incomplete WAL | Require two checked healthy anchors, either equal or the exact related alternating pair. Validate the bound current `RootSet` and initial root metadata, and the mode-specific predecessor witness. Ignore or retire the admitted incomplete WAL only after those checks. | `Healthy(g)`, with descendant checks on demand. |
| `Opening`, complete WAL | Validate the complete stream and its exact base/target bindings, checksums, extent and frame rules before replay writes. At least one valid anchor exactly matches a declared side. Any stale peer must satisfy the exact alternating base witness. Inspect the preserved base `RootSet` and its allocation state to admit frame destinations. Validate the target root from the checked frame overlay. Synchronize the complete WAL, apply idempotently, synchronize both target anchors in the guarded repair order and retire WAL. | `Healthy(g+1)`. A valid complete WAL can roll forward even if its original sync acknowledgement was interrupted. |
| `Opening`, malformed or divergent durable state | Reject malformed anchors/WAL/roots according to the wire contract. Retain rejected durable bytes. | `corruption` or precise I/O error, with no published owner. |

Writable admission includes the durable WAL name binding in the wire
contract. Any new WAL file and its directory entry are synchronized before
commit admission. Reconcile a failed or interrupted open before allowing a
writer to arm.

Incomplete redo cannot have admitted a main write. With a valid complete redo, the
installation sequence preserves source content until it is safe to retire, and recovery
always reconstructs the named target. The two-anchor rule deliberately fails closed with
a missing or invalid peer in clean/incomplete-WAL mode. Validated recovery permits lazy
descendant verification; an explicit complete integrity check has its own bounded
traversal. None of these transitions establish physical power-loss qualification.

## Refinement witnesses

- Compare point/range/scan results and stable identities against a serial reference across private statements, commit conflicts, pinned old roots and consolidation. Cover absent-key races and table fallback before promoting finer conflict validation.
- Explore acquire/publish/release/reuse schedules, including a dormant old transaction, a stalled acquisition handshake, same-address different-birth cache entries, concurrent fault-in and checked exhaustion. Verify lock order, frame lifetime and retirement witnesses separately from native atomic capability.
- Generate allocator splits, extent growth, recycle and retire-ledger maintenance under finite budgets. Check the partition, ownership, limits and exact pre-arm preservation, including failed closure and initialization from generation zero.
- Cut every WAL, main/anchor and retirement boundary in the v3 layout, including torn frames, conflicting anchors, repeated replay, root or descendant corruption and already-applied redo. Compare exact metadata, reuse permissions and logical rows against the appropriate old or target oracle.
- Measure the admitted memory, write-page counts, lazy open and cache working set on real workloads. Verify disclosure of checked bounds, retained snapshots and deferred corruption.
