# V3 bounded group commit for exact-hit replacements [I]

- Refinement of GFS-TX-001, GFS-TX-TABLE-001, GFS-STORAGE-001 and GFS-FINAL-PAGED-HTAP-001.
- Composition [exact-hit row validation](v3-row-version-validation.md), [logical revisions](v3-logical-table-revisions.md), [sparse edits](v3-sparse-transaction-write-set.md), [root epochs](v3-root-epochs.md) and [file foundation](v3-file-foundation.md).

An optional admission mode allows overlapping commit calls to share one
physical publication. The SQL transactions remain independently prepared and
own their private snapshots. Only successful immutable-key BIGINT primary-predicate UPDATE histories
with a combined maximum of 64 disjoint observed (table, key) pairs, including
enumerated absences,
may share a generation. The [bounded erasure refinement](v3-bounded-erasure-rebase.md)
extends the same admission to mixed unchanged-key UPDATE and DELETE histories
when the entire group changes one row-backed table. The requests overlap in real time. Their serial order
is queue order within the captured group; no observer can require an
intermediate root between their overlapping invocations and responses. The
single publication is the linearization point for all accepted members.
One participant can update several tables within the total pair bound.
Every observed table must be a written table and the whole participant
history must satisfy the [bounded predicate admission](v3-bounded-predicate-validation.md). A grouping decline retains
that participant's full ordinary transaction and its atomic outcome.
Physical generation and record versions identify changes, with monotonic
logical versions rather than a count of API commit calls in this mode.
No external transaction identifier, catalog or durable second authority is
introduced. The existing synchronization and recovery semantics apply to the
complete union. All group members are durable together or an indeterminate
outcome requires reopen under the ordinary file contract.

## Admission and sequencing

A caller confines its transaction handle to its own thread for the entire
commit. It borrows a fixed-capacity queue through a strong database owner and
registers a stack request containing the live private context. There are at
most eight waiting and eight captured requests. The queue lock protects
registration, capture, completion and outcome delivery. No file or writer
lock is held while a caller waits. The first queued participant becomes the
leader, optionally waiting up to 200 microseconds on the monotone clock for
additional callers; reaching capacity ends this collection. The leader
captures exactly the queued prefix and relinquishes the queue lock before
acquiring writer ownership. Subsequent callers
can enqueue while it transfers pages. A full queue delegates the current
request to the existing serialized commit route. Its overlapping invocation
may linearize before or after a captured group. This admission does not claim
fair mutex scheduling or whole-operation wait freedom.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Eligible private transaction, queue space | Register its borrowed request under the queue lock. During collection only, signal the front request if the collection guard admits capture. | Waiting, with the caller and database owner live. |
| First waiting request, idle queue | Become collector, wait for the bounded interval or the existing capture guard, remove the current queue and enter publication. | At most eight captured requests, all still live. Admission during publication is silent. |
| Captured request set, sole writer | Check health and the current registered generation. For the exact private guard below, use retained immutable inventory. Otherwise acquire exclusive file access before ordinary checkpoint admission. Select immutable-key writes ordered by table and key and compare each member against the actual latest descriptor and retained original owner. | Compatible private union, decline or checked pre-arm failure. |
| Member's original descriptor changed | Reuse exact row-dependency proof against original and latest, with schema, cardinality/work, placement and version/value guards. | Stale disjoint rows may rebase; a newly present key, changed hit or incompatible shape declines grouping. |
| All member witnesses admitted | Require disjoint (table, key) pairs, unchanged selected RowIds, exact current fixed-cell extent and total at most 64 observed keys. Copy bounded replacement rows into per-table private overlays bound to the latest owner; stage row-directory path copies and catalog descriptors together with one writer and publish one catalog root. | One prepared successor. Two members requiring one key in the same table cannot share a group. |
| Group declined by shape, overlapping key, dependency or definite conflict/capacity/unsupported resource rejection before arm | Invoke ordinary individual commit in captured request order; each validates actual preceding publication. | Independent success, definite rejection, conflict or indeterminate as in the existing route. |
| Group preparation returns a reached non-decline checked error | Return that common error to all captured members; keep their active private contexts. No file generation has been advanced. | No speculative retry hides the reached error. |
| Complete group plan | Use one existing file commit and the prepared publication owner. | After durable acknowledgement update exact catalog extent, publish once, tear down every successful member's private context. |
| Common returned indeterminate from the armed publication | Mark file/database poison through ordinary publication path and release all captured private contexts. | Every member receives indeterminate; reopen resolves complete union. An already poisoned owner rejects before preparation and preserves active private contexts as on the ordinary route. |
| Leader completion | Under the queue lock mark each captured request complete and signal each follower individually. Return to idle and signal only the next queued front, if present. | No request pointer is used after releasing the completion lock. Each caller returns only after its own acknowledgement. |

### Exact predecessor under writer ownership

The [private preparation window](v3-durable-read-overlap.md) applies to
the whole captured set only when every private catalog belongs to the same
file and exact registered current root. Require each SQL snapshot to agree
with that root and each observed name to correspond to a private write,
including the reverse inclusion. Compare the equally sized ordered sets in
one simultaneous walk, stopping at the first mismatch. This costs linear
name bytes in the admitted observations with constant extra space and no
lookup or allocation per name. Never substitute a logical revision for
this exact epoch. Each participant must own the same immutable checkpoint from ordinary
admission at this anchor. With writer ownership try the existing checkpoint
mutex once. A busy slot or a miss declines to ordinary gated admission.
Require matching epoch address and shared ownership in the slot, exact
checkpoint identity in all members and ordinary cache eligibility (128
tables and 16 KiB of names). Check the shared immutable extent once.
Release the mutex before waiting on a gate, reading a page or planning.
An older private transaction may replace the slot after admission without
revoking the pinned proof. Never skip a miss and its possible I/O error.
Match the current checked extent through
every table identity, row, cell, byte, key-order and rank coordinate, or
require an independently measured checkpoint if there is no such extent.
An unqualified participant routes the entire set to existing gated planning
and revalidation. Inspect no shared reader bindings. The cache
lookup retains no mutable borrow.

The writer mutex keeps the actual predecessor fixed. Retain the first
qualified immutable inventory synchronously through combination. Keep all
registered roots and borrowed requests live under the existing captured
request protocol. Every schema, observation, original key, absence, work,
dependency, shape, duplicate and catalog capacity guard retains its order.
The inventory removes only repeated current-root discovery. The union
writer reads registered immutable pages into private storage and prepares
one ordinary candidate. Decline or reached rejection releases sole writer
ownership before any existing independent retry. A complete candidate
takes the exclusive file gate under the same writer before any publication
owner, mutable file transfer, arm, cache settlement or acknowledgement.
All worker observations and earlier snapshots remain ordinary. A stop
request, scan grant or queue event conveys no durable commit authority.

For P captured callers, T tables and observed names of total length B,
charge at most O(P + T + B) additional predecessor and name checks
under the writer, plus existing root membership and statement eligibility.
The fixed bounds P ≤ 8 and T ≤ 128 admit no catalog-dependent allocation
for this guard. One existing checkpoint owner is copied privately, with
no extra file read for the inventory. All sparse positional reads, union
storage and rejected preparation followed by ordinary per-member planning
retain their reached costs. The writer remains serialized throughout,
while readers can admit the older publication until the gate request.
No writer-gate fairness or elapsed deadline follows.

Hold the leader on an actual root-qualified planning read after capture.
Require a new SELECT to finish on the predecessor during that pause, then
one common successor receipt and the ordinary pinned answer. Prepare a
second exact group and open an older private mutation that replaces the
slot. Cut the current catalog read on the miss. Both callers must retain
their active requests, receive the same I/O failure and publish nothing.
Check changed
roots, overlapping edits, ordinary first errors, allocation rejection and
indeterminate transfer separately. Native qualification remains pending.

### Directed handoff

Each stack request owns a condition variable with one possible waiter, its
calling thread. Its queue membership or capture keeps that caller inside
commit. All signals occur under the queue mutex before the owner can return
and destroy the condition variable. No publisher dereferences a captured
request after unlocking for delivery. The complete flag and idle front
identity remain the only guards for returning or taking leadership. A signal
preceding the wait (including during the collector test hook) is harmless
because the predicate is rechecked under that same mutex.

The collector remains at the front until capture. Its timed predicate admits
a full queue or, in automatic mode, a count at least equal to the current
registration hint. The hint supplies no ownership or ordering guarantee.
Expiry and spurious wakes still use the ordinary predicate wait. For P
participants there are at most P − 1 explicit admission signals, P − 1
follower acknowledgements and one successor signal, each addressing at most
one waiter. This bounds explicit wake targets by O(P) even at capacity.
Spurious wakes and scheduler delays are outside that count. At most sixteen
admitted callers own one wait object each across capture and publication.
Native synchronization failure retains its existing environmental boundary.

A single member delegates to the ordinary path. Ineligible SQL histories
and memory owners bypass the queue. With the opt-in profile, autocommit
UPDATE with a binary equality predicate and DELETE with a simple scalar
equality predicate prepare through the same private transaction interface as
explicit mutations. Its incompatible equality statements use ordinary private
planning after staging, with the same SQL validation and failure order. Other
autocommit mutation shapes keep their existing dispatch.

## Invariants and limits

Every admitted source binds a registered immutable epoch and one exact
`PagedSparseWriteWitness`. Before copying, check complete schema and immutable
key shape, original and successor RowId, source cardinality and fixed-width extent, current checked cardinality within the retained SQL work bound, monotone high-water and placement identities. Reuse earlier
checked metadata only under its actual epoch and owner. When physical
identity changed, the existing exact row proof validates the original/value
and current witnesses; an unsupported rebase declines. Since all admitted
updates only read their selected rows and immutable schema, no member changes
any other member's selected values, predicates, visibility or resource geometry within the newly checked domain. Publication assigns the same new version to disjoint changed rows;
a later observation still detects an intervening change and ABA. There is no
new durability protocol and the same page and WAL limits govern the union.

All queue storage is a bounded array of borrowed request pointers. Each
leader settles the captured request set before releasing it. Waiters use a
condition variable, with no polling or detached worker. Standard native
mutex/condition-variable infrastructure failure remains the existing C++
exceptional environment boundary; recoverable allocation and I/O paths use
`Result` and complete all queued requests. The group lock is never held while
obtaining the writer/file authority. No concurrent mutation of a private
transaction handle is admitted.

For P <= 8 callers, K <= 64 distinct edited keys, C <= 32 columns of the
admitted fixed-width table, T touched table sources, M catalog tables, maximum
name length L and H the aggregate checked lookup height, admission costs
O(P + T L log M + K log(K+1)) bounded table/key-set operations, O(K C)
cell copying, and O(K H + K C) checked row work when versions need revalidation
at the format's fixed page size and fanout. Complete checkpoint admission and
the catalog name-tree rewrite retain their existing bounds.
The ordinary physical union planner stores its existing checked sparse
records and path unions; unsupported physical geometry may use its ordinary
full table reconstruction, with the existing O(sum(N C)) and I/O bounds
for the touched tables. The
private combined overlay retains O(K C) values and O(K) nodes, plus the
existing bounded member owners and ordinary plan. A declined group adds at
most the bounded admission/traversal cost before at most P ordinary commits.
The one coalescing interval is bounded, other lock and I/O service times are
observed rather than claimed as upper wall-time bounds. No queue creates
unbounded additional participants, disk state or retry.

## Refinement witnesses

While the first batch is paused at durable I/O, enqueue two callers in
known order. Verify that only their front takes the next collection role,
all four callers complete, and both disjoint unions survive the handoff.
Verify same-snapshot and stale disjoint exact-hit transactions on one and multiple tables (including equal key values in distinct tables), same-key
conflict and ABA, mixed incompatible shapes, capped queue, pinned snapshots,
atomic reopened union, serial/autocommit controls, and reached native
pre-arm/arm I/O failure. Check the physical generation delta and sync count
against individual commits. Retain independent checks of result/error
ordering and worker acknowledgement, and measure throughput/latency/RSS
with one, two, four and eight overlapping commits at representative scales.
General group commit for arbitrary SQL and acknowledgement before checked
home transfer remain separate refinement obligations. The optional
[deferred home checkpoint](v3-deferred-home-checkpoint.md) uses its own
checked file-level admission and recovery contract for the complete group.

The [local paired measurements](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/multi-table-results.md)
exercise one- and eight-participant two-table groups at 10,000 and 100,000
rows per table. In the 100,000-row eight-participant profile, 32 successful
UPDATEs used four median publication generations in the candidate grouped
COW and deferred modes, with or without independent membership changes.
The preceding grouped COW route used medians of 32 and 31 update generations,
respectively. Membership mutation generations are accounted for separately.
Armed WAL and main failure witnesses verify the complete multi-table recovery
outcome, and a pinned old owner verifies complete earlier values.

## Caller-owned physical receipt [I]

Before synchronous admission the caller may lend one initially empty optional
to its request. Its lifetime and exclusion are identical to the borrowed
transaction. Only the publisher writes it, after successful file adoption
under writer authority and before completing that request. A shared physical
generation supplies the same whole receipt to each requesting member.
Individual fallback captures each successful publication before the next
participant runs. Delivery follows the existing queue mutex handoff.
A later writer cannot overwrite a returned value. Empty, read-only, memory
and uninstrumented commits supply no receipt. Every failure keeps its ordinary
transaction outcome and supplies only the original error. The caller must
never infer the outcome of an indeterminate publication from a previous sample.

Refine by erasing the optional output to obtain ordinary commit. Check
read-only after publication, closed handles, independent successors and
overlapping writers. Storage and work are constant per participant, bounded
by the admitted group, with no additional I/O or allocation after arm.

## Scheduling of acknowledged SQL generations [I]

Refines GFS-TX-001, GFS-STORAGE-001 and GFS-BENCH-COMMIT-001.
An observation belongs to one open file owner and one physical generation.
An application can attach its own operation ID to the copy returned at
commit. Recovery ignores all observations. The format, durability barriers,
admission and SQL publication order retain their existing authorities.

| State and guard | Action | Successor and observation |
| --- | --- | --- |
| Idle, accounting disabled | Use ordinary admission and publication. | No clock samples or receipt. |
| Observed owner, first enqueue | Timestamp the head under the queue mutex. Freeze the count and elapsed interval at capture. | One batch description. A full queue bypasses capture. |
| Captured, at least two members | Attempt the checked union. On success record all actual participants. | The complete observation is identical for each member. |
| Union declined with ordinary delegation permitted | Keep the captured count, queue interval and elapsed attempt. Execute individual writers in capture order. | One participant per successful publication. Common intervals repeat as context. A singleton skips union planning. |
| Writer requested | Time sole-writer acquisition and each initial exclusive gate request. Separately count time from writer acquisition through entry into the catalog publisher. | Preparation includes initial gate waits. A transport gate reacquisition remains in the physical interval only. |
| Definite rejection, conflict or uncertain publication | Preserve the ordinary outcome, including context disposal and owner health. | No new schedule or receipt. |
| File adopted and SQL owner published, writer held | Attach the prepared values to that physical generation before releasing the writer or completing any participant. | A maintenance generation cannot inherit that schedule. Capture by value and deliver under the existing mutex handoff. |

Use the monotonic clock only when selected at open. Queue time includes
waiting behind a prior publisher and timed collection, excluding mutex
entry and acknowledgement. For a declined union, the shared attempt includes
speculative writer wait. Successful individual preparation excludes it and
earlier fallback publications. Measure the final writer acquisition attempt,
excluding private statement execution and earlier speculative autocommit
routes. An append's intervening private evaluation belongs to preparation.
Forced retirement is nested in physical publication, as are synchronization
waits and transport gate return. Explicit checkpoint, reconciliation and
result delivery require independent measurement.

Under the queue mutex assign one increasing owner-local capture ID when
observing each frozen batch. Reserve zero for bypass and exhaustion. After
the maximum value, permanently omit identification for later captures.
Never wrap or change admission because an observation is unavailable.
With zero ID, report shared time per receipt and omit cross-generation
capture totals. A fully rejected batch leaves no successful receipt.

Assign one application correlation ID to each request. Associate the
receipt with its owner lifetime and generation. Count transfers once per
generation. Count queue and declined-plan time once per capture, including
when a member fails. A receipt cannot identify skipped or rejected peers.
Keep caller wall time separately, including statement staging and delivery.

Existing mutexes protect both capture and delivery. The sole writer installs
the schedule before releasing authority. A read of the owner's last sample
must check its physical generation. Observation adds constant private and
retained space, no allocation or I/O, and O(P) fixed copies for P <= 8 callers.
The declined plan and all ordinary successors remain charged. No scheduling
or wait-time guarantee follows from the fields.

Review against the existing [overlapping writers](../../../tests/concurrent_writer_fault_tests.cpp)
and [receipt lifetimes](../../../tests/engine_tests.cpp). Verification of the
new fields remains open, including independent owner replacement, disabled
clocks, prefix settlement, interrupted publication, physical maintenance,
unequal capture and publication counts and two adjacent groups in flight.
