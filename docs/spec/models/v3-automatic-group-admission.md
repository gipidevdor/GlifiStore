# V3 adaptive admission of bounded group commits [I]

Requirements `GFS-TX-001`, `GFS-TX-TABLE-001`, `GFS-CONC-PUB-001`,
`GFS-FINAL-PAGED-HTAP-001`.
Decision [ADR 0105](../../adr/0105-v3-automatic-group-admission.md).
Composition [bounded group commit](v3-bounded-group-commit.md),
[bounded primary predicate validation](v3-bounded-predicate-validation.md),
[bounded primary erasure rebase](v3-bounded-erasure-rebase.md),
[automatic small checkpoints](v3-automatic-small-deferred-commit.md).

## Authority and modes

The existing group planner, writer authority, queue and durable protocols
remain authoritative. An additional automatic selection preference may admit
the already existing group strategy only when overlapping prospective bounded
file-backed mutation owners are observed. The explicit `enable_group_commit`
preference retains its existing unconditional admitted domain and collection
interval. Disabling both preferences selects the original individual route.
Memory-only transactions never participate.

The database holds one atomic count of admitted prospective group participants
with a fixed capacity of sixteen, twice the existing maximum group membership.
Each thread-confined transaction may own one registration until it loses its
bounded predicate history or releases its context. This count is a dispatch
hint. It never proves row compatibility, key absence, page ownership, ordering,
SQL validity, durable outcome or the number of callers that will subsequently
commit. Native lock-free capability is required for the fixed-width counter;
queue and writer operations retain their existing blocking semantics. The
counter uses bounded compare/exchange admission and relaxed observations. Its
exact ownership invariant governs release, while a stale observation can only
choose one of the ordinary already checked strategies.

## Guarded states and transitions

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Unregistered file transaction, parsed UPDATE/DELETE with a predicate and no preceding disqualifying history; automatic mode | Try bounded counter admission before evaluating the statement. | One transaction-owned registration or ordinary unregistered admission. No new SQL failure arises from hint admission. |
| Registered history, successful already-proved bounded mutation | Retain its registration through private preparation and possible commit. | The original ordinary statement result and row-dependency proof. |
| Reached other statement, rejected or unsupported bounded predicate, private ordinary publication, or release | Drop registration at statement exit or context destruction. | The original result and successor state; no registered abandoned owner. Parse rejection before database-dependent evaluation retains previous history. |
| Autocommit admitted equality shape, explicit preference or registered overlapping count of at least two | Select the existing private bounded preparation dispatch. | Existing ordinary binding, checked outcomes and private owner; unsupported shapes follow ordinary fallback. |
| Completed bounded private mutation, explicit preference or registered overlapping count of at least two | Enqueue under the existing fixed capacity. Otherwise use ordinary individual publication. | The existing admission and exact group/individual validation; count is not consulted to authorize publication. |
| Automatic leader captures its existing queue | Collect for at most the existing 200 µs interval, with early capture if the queued count reaches the current registered hint or queue capacity. | A single member settles individually; a captured group follows the existing full independent planner checks. A count change without a notification can delay only until the original timed wait expires. |
| Successful, rejected or indeterminate commit, rollback or destruction | Release registration only when the owning context ceases to be prospective. | Same private state and durable failure outcomes as the selected existing route. |

A successful registration has a unique owner and exactly one release.
The upper bound is the finite admitted registration count; additional
prospective callers decline the hint and preserve their ordinary route.
No pointer is published through this count. The existing queue remains the
sole owner of borrowed group request pointers, and no new lock is acquired
while holding file authority. Each participant can observe a different count;
therefore independent commits may overlap the group as in the original model.
A transaction that retains a speculative registration without committing may
cause another caller to spend the bounded collection interval. Registration
never delays incompatible or already-disqualified histories. Destruction does
not wait for a participant that never commits.

Admission uses O(1) storage per admitted database and per transaction, at most
eight counter compare/exchange attempts, and one atomic decrement per owner.
Counter contention can decline hints without additional retries. The existing
group queue has at most eight waiting and eight captured requests. All
preparation, durable I/O, ordinary fallback, snapshot and recovery bounds of
the selected group or individual strategy remain unchanged.

Verify the unchanged explicit mode, automatic single/simultaneous admission,
read-only and failed/unsupported history removal, abandoned transaction
release, capacity, same-key conflict, pinned predecessor and exact durable
reopen. Verify ordinary and automatic control with overlapping explicit and
autocommit mutations, exact grouped generation count and fault witness.
Native Release evidence must compare one, two, four and eight writers against
the exact preceding ordinary default and same-source automatic opt-out,
including final checkpoint, RSS, write amplification, conflict and P99.
The [paired native qualification](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/adaptive-group-results.md)
retains 240 observations across 16 shapes and five native/reference arms, with
three paired repetitions. Both native sources use one configured worker and
the established small deferred commit preference. The candidate automatic,
individual and explicit controls share the same source and durable transport.
The fixture executes 32 alternate bounded UPDATE/DELETE mutations on disjoint
six-key intervals and explicitly checkpoints after the last acknowledgement.
Each admitted result verifies every row and the reopened relation.

At 10,000 rows and eight writers the steady total throughput is 164.5→899.5
mutations/s (paired ratio 5.766), and 126.2→335.0 with independent membership
edits (2.707). The reference reaches 241.6 and 192.3/s. At 100,000 rows,
the corresponding rates are 151.6→603.5/s (3.982) and 118.5→276.2/s (2.331),
versus 235.5 and 202.8/s. Eight writers share four physical main mutation
generations in each 32-mutation profile. All admitted native observations
have zero conflicts. The paired commit P99 ratios for eight writers are
0.108/0.168 at 10k and 0.350/0.379 at 100k. Single-writer steady paired
throughput ratios against the prior are 0.942 and 1.059 at 10k/100k; the
same-source automatic/individual ratios are 0.984 and 0.978. Single-writer
stale ratios against the individual control are 1.002/0.946, including the
bounded delay caused by prospective idle owners. The 100k single-writer stale
commit P99 increases by 18.6% against the previous ordinary default. These
short and tail controls remain part of the accepted evidence. The measured
concurrent range supports automatic default selection; physical media
qualification and general group composition remain open.
