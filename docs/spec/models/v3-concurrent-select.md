# Concurrent V3 SELECT over one file authority

This refinement of the [durable SQL snapshot](v3-durable-sql-snapshots.md),
[file root ownership](v3-file-root-ownership.md) and
[engine concurrency](engine-concurrency.md) models permits independent
synchronous SELECT calls on one database owner to overlap their read-only
file operations. The SQL result, work debit, encounter order, binding and
first-error contract remain those of the selected scalar or relational
operator. The existing immutable publication and one file authority still
select and retain the exact committed generation for each statement or
explicit transaction.

## Ownership and guarded transitions

At durable open, allocate one bounded array of SELECT cache lanes. Its
size P equals the already admitted maximum participants, from one to
sixteen (default one to eight according to native hardware concurrency).
A lane owns one scalar cache (including its binding, point, range, count,
sum, grouping and TEXT gap entries) and one relational range cache. The
first lane is also the writer's existing binding authority. One admission
mutex protects a free-lane bit mask and a FIFO of borrowed synchronous
waiters. Binding-cache owners never move. The file-owner mutex admits shared SELECT and
[private preparation](v3-concurrent-private-preparation.md) access and
exclusive active-file mutation access. The file, lane array, epoch
registry and published generation remain owned by the same live database.

| State and guard | Action | Result |
| --- | --- | --- |
| Prepared SELECT or private staging, one live database owner | Under the admission mutex take the lowest free bit. If none is set and fewer than W waiters are linked, increment the count, link one caller-local waiter at the tail and wait for its own assignment with the mutex released. | One private lane admission, with at most P simultaneous admitted readers. A queued database SELECT owns no epoch. An explicit transaction keeps its existing pin and private view. |
| No lane available and W callers already linked | Reject before constructing or linking the waiter, touching a cache, acquiring the shared file gate or staging changes. Recheck atomic owner health before reporting saturation. | Ordinary health error or `busy`. Existing waiters keep their order. |
| Reader releases a lane after leaving the file gate | Under the admission mutex, return its bit if the queue is empty. Otherwise unlink the head, decrement the count, assign this lane directly and signal only that waiter before unlocking. | A younger arrival cannot steal the assigned lane. The oldest queued caller can proceed on any released lane. |
| Lane admitted | Acquire shared file ownership. Writer acquisition uses its separate writer mutex then exclusive file ownership and never acquires a lane lock. | A stable healthy-file check and immutable file/epoch registry access, or the ordinary poison rejection. A queued lane owner exposes no cache data before it acquires the file lock. |
| Database SELECT admitted and healthy under shared file access | Acquire one bounded immutable publication after admission, before bound values, schema or page access. Use that epoch for all sources, including subqueries. | Stable current root or the ordinary acquisition error. A commit published while queued is visible at selection. |
| Explicit transaction SELECT admitted and healthy | Borrow the transaction's exact root and private overlay. | An intervening commit cannot rebind the transaction. |
| Secondary lane under the shared lock | Copy only the first lane's writer-published construction metadata when its weak owner differs. Construction entries are fixed-size values, published only under exclusive file access. | Optional canonical extent belonging to this file and exact published epoch. No shared mutable binding entry, observation, point, window or relational result is copied or borrowed across lanes. |
| Shared reader, checked retained epoch and caller-owned lane | Execute the ordinary scalar or relational SELECT. Use checked snapshot page, row and directory reads into cursor-private scratch and private result/spool owners. The native positional read never changes the file's seek position or its clean-page cache. Bindings and learned results stay in the held lane. The original owner/generation, resource, parameter and SQL checks still govern every reuse. | Owning result or ordinary first reached diagnostic. Transaction-private rows remain owned by the invoking thread-confined transaction. |
| Scalar SELECT has completed every possible checked cursor call and owns its staged rows | End the physical read under shared access. Release that gate exactly once before independent DISTINCT teardown, sorting, slicing, ordered-window retention and private output completion. Keep the assigned lane. | An exclusive writer can publish during this private tail. No later file, binding or registry borrow. |
| SELECT completion, rejection or unwind | Release shared file access if still held, then release the lane last. | No shared cache modification by a retired invocation and no leaked admission on failure. |
| Exclusive active-file mutation, commit, file health transition or reclamation | Acquire writer ownership, wait for admitted shared operations to leave the gate, then install or publish under exclusive ownership. A single bounded writer can privately plan against its exact published epoch under writer ownership before acquiring the exclusive gate, using only immutable file reads. A prepared [durable transport](v3-durable-read-overlap.md) can temporarily release only the file gate. The writer may access the first lane's binding cache only while holding the exclusive gate. | One unchanged transactional publication authority, ordinary epoch registration/reclamation and poison rules. |

At open admit `max_waiting_readers` W in [0, 65536], default 64. Reject larger
values with `invalid_argument` before file creation. Zero allows immediate
grants only. Under the admission mutex the count equals the number of linked
nodes. Compare against W before increment and decrement only on removal of
a nonempty head. A directly assigned waiter already counts against P.
For the [durable SQL snapshot decision](../../adr/0055-durable-paged-sql-snapshots.md),
the statement pin is taken after lane acquisition. Durable database query
and execute entry points, including paged forms, prepare SQL before requesting
a SELECT lane. Syntax and queue errors thus precede publication admission.
Mutations use their ordinary implicit transaction after preparation. A failed
admission creates no statement pin. Selection under the shared gate sees one
committed epoch even during private transfer, with ordinary health, hazard
capacity and retry diagnostics. The temporary owner expires before the lane
returns, including on failure. At most P autocommit SELECT root borrows can
overlap per file. Waiting autocommit SELECTs use zero root pins. Explicit
transactions and writers retain independent roots under the registry cap.
Verify a publication between enqueue and grant with both scalar and relational
queries. Check that the retained transaction still reads its earlier epoch.
Verify busy rejection at capacity, subsequent grant and reuse, immediate
admission with zero waiting capacity and invalid configuration.

Each admitted lane is either executing, reserved for its admitted caller,
or assigned to one dequeued waiter until it resumes. Together with the free
bits these states partition exactly P lanes. A nonempty queue implies an
empty free mask. The database initializes only the low P bits of a 32-bit
word before publishing its handle. Only a nonzero mask is scanned. A
waiter constructs its private condition before linking, waits on its own
nonthrowing assignment predicate and reacquires the same mutex before its
stack owner can expire. Notification completes under that mutex. A signal
before the caller sleeps, a spurious wake or a delayed resumption cannot
lose a grant. The list borrows no node after that mutex is released by
the assigning thread. No user callback or query holds the admission mutex.
Only the fault-engine queue observer may signal enqueue while holding it.
That observer never waits or enters the engine.

Neither file-gate mode overlaps lane admission or release. No
operator acquires another lane, upgrades shared ownership, or starts an
internal worker batch requiring the file lock. A transaction's root can
outlive a read admission. The file remains live through read completion
because the public handle or transaction retains the database owner. The
shared gate protects reader access to `File::Impl` health and registry fields;
no shared metadata mutation, pin-cache update or registry registration may
overlap this access. Checked physical durable transfers may overlap under the
separate writer authority and its nonintersection admission. Registry membership and control-block comparisons are
read-only under this gate. Other strong owners can release independently.
Darwin's checked positional read borrows a stable descriptor and distinct
scratch buffers, with per-call transferred-byte and error state.

Construction metadata is not a cache of row values. It references only
writer-acknowledged, exact-generation table descriptors; every lane checks
actual registered ownership before using it. Other optional proofs are
learned independently and keep their weak epoch owner and normal bounded
admission. Older entries never supply another owner or numeric generation;
writer publication need not enumerate and invalidate every private lane.
All readers of the old root preserve its original catalog and checked
views. Indeterminate publication poisons the file under exclusive access;
a later admitted reader rechecks health even when its epoch was pinned
before that publication.

## Terminal scalar handoff

The physical read ends after the final cursor use. During detachment the
lane lease and the statement's checked epoch owner stay alive. The epoch
descriptor is immutable and never re-registered. Cursor destruction drops
only private scratch and ordinary references. No SQL evaluation, fallback,
lazy value retrieval, page callback, active-file descriptor access or binding
cache operation can follow this transition. Scalar sorting uses the private
row vector, compact cells or an independent private spool, statement-owned
keys and checked order coordinates. A page destination belongs to the caller
through completion. Pending optional windows and aggregate evidence are
private lane entries qualified by their ordinary generation checks. Writer
use of the first lane is confined to its disjoint binding member. The scalar
lane stays assigned during output completion and unwinding, including on
late work, allocation or spool failures. Their original first error and
logical debit are preserved independently of later commits.

A terminal poison while still queued or granted before checked file access
rejects both pinned and fresh readers before SQL execution. A successful
physical read can finish computing its owned old-root answer after a later
publication or poison. That invocation is already linearized on its admitted
healthy root. Later invocations still recheck health. Relational sources,
private staging, early rejection and any return preceding this handoff keep
their ordinary gate discipline. A fault-engine witness can pause after gate
release with the lease still held. Require publication before resumption,
the exact original ordered result and successor visibility. Check queued
poison, lane reuse and failed post-scan result preparation. The handoff
requires one conditional unlock per admitted scalar operation, O(1) space
and zero additional SQL work, file requests or row copies.

## Bounds and verification obligations

Admission, enqueue, directed grant and release each take O(1) protected
work. The owner retains one mask, a mutex, two counters and two queue endpoints. Q ≤ W
saturated synchronous callers retain O(Q) additional stack storage, one
fixed waiter per blocked call, without owner heap growth. An immediately
admitted call constructs no waiter. No worker, internal job, polling or
broadcast is needed. Clients waiting for a lane retain no shared file
access. FIFO assignment begins at enqueue and does not guarantee execution
order, bounded scheduling time or writer fairness. No lock-free assertion
is made for SELECT, writer progress or the
whole database operation. The existing publication handshake and epoch
lifetime remain independently bounded.

For C the retained per-lane cache extent (four schema bindings of at most
128 columns and 16 KiB schema streams, at most two fixed 32-cell point hits
per binding, one optional eight-page [point memo](v3-paged-table-read.md#bounded-native-point-page-memo)
per lane, four short ordered windows and four
relational ranges of at most 64 KiB retained BIGINT values each, bounded
projection ordinals and names, and the fixed count, sum, grouping and TEXT
gap entries), retained optional cache space is O(PC),
plus O(P) synchronization state and the unchanged registry bound. Only a
file-backed owner allocates lanes. The first lane preserves the serial
reader/writer cache handoff, including when P = 1. Secondary lanes copy at
most four fixed construction descriptors on owner change. Each invocation
has the same independent row, cell, SQL work, file request and result
limits as before. If one admitted operation needs time T, private space S
and file reads R, its costs remain T plus bounded admission, S and R;
up to P active operations use the sum of their independent costs. There is
no increased file-read allowance or skipped canonical validation due to
concurrent access. Waiting time is scheduling-dependent. The lane strategy
must be qualified with paired native Release observations, including serial
controls and competing writers.

Verify simultaneous scalar point and relational reads on the same public
handle with distinct arguments and exact values, while another thread
publishes a mutation. Retain an old explicit transaction across publication
and compare it with new autocommit results. Exercise private overlays,
consolidated and row storage, validation errors and admission with more
callers than lanes. Run the native correctness and race profiles. Check
directed handoff with two blocked lanes and two ordered waiters. Keep the
first lane blocked while releasing the second. Require both fresh and
retained readers to progress in assignment order, including a rejected
reader's release. Measure
latency, completed throughput and process RSS independently of setup and
maintain the original concurrent fixture's sequence and rollback oracle.

## Cooperative row boundaries for scalar reads [I]

This extends [ADR 0111](../../adr/0111-v3-terminal-scalar-read.md) to
nonterminal suspension. With one SELECT lane and one exact epoch still
owned, allow a complete scalar row visit or private aggregate replay to
finish. Every 8192 completed ordinary input steps, after all reached
checks and before the next cursor request, sample one atomic writer-demand
bit. A clear sample keeps existing shared ownership. A set sample releases
and immediately requests shared authority again. A fault-engine reader can
force this transition through its thread-local scan observer even without
a pending writer. An exclusive publisher can now install a successor. This
is a scheduling opportunity, with no fairness guarantee.
On resumption check terminal health under the reacquired gate. A poisoned
owner rejects further access as indeterminate. An earlier error or early
return keeps its ordinary priority. No private result can escape a rejection.

The unique writer under the writer mutex advertises demand before acquiring
exclusive file authority and clears it on every exit from acquisition,
including failure. A synchronous transport that borrows the raw exclusive
gate advertises throughout the borrow, because reentry occurs internally.
A private planner outside that borrow keeps the bit clear. Demand is a
relaxed scheduling hint only. The reader can miss a newly arriving writer,
observe stale demand or yield during a transfer. Each outcome is safe under
the ordinary gate, root, resource and terminal-health checks. Never infer a
generation or file state from the bit. A caller never waits for it to clear.

The guard retains its lane throughout, takes no writer or admission lock
during handoff and never uses an unguarded page reader. Retain the old epoch
registration, cursor frames, input membership, statement-private counters
and ordinal. The writer may update only the first lane's disjoint binding
state. It cannot revoke an acquired immutable cursor binding. Physical
reclamation keeps the retained root authoritative. Typed probes still
consume their original page and work allowances on that root.
Terminal detachment retains its separate completion rule. A reader that
never borrows a gate uses ordinary evaluation.

For R visited rows across passes, admission adds O(R) integer checks,
at most floor(R/8192) new shared acquisitions and O(1) private state.
Page work, logical predicate order, fold order and first failure within
each uninterrupted interval remain unchanged. Admission, I/O and scheduling
delays have no wall-clock bound. Use the durable overlap fixture to force
a commit during a suspended scan and require its precise old answer, then
the new answer after a fresh bind. Repeat with terminal poison. Attempt
physical reclamation during the pause. Require `busy` with no installation,
unchanged old and new SQL views and safe reclamation after pin release.
A noncontended scan takes at most floor(R/8192) relaxed observations and
zero cooperative unlocks when every sample is clear. Writer advertisement
adds O(1) bounded operations per gate request or synchronous borrow.
