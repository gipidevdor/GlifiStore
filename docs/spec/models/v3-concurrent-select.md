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

[Optional call withdrawal](bounded-read-withdrawal.md) admits a deadline
and per-call cancellation in the same FIFO. Declined nodes are removed
in constant time. A grant racing a cancellation is returned by ordinary
handoff before the first statement step. When requested, the coordinator
also observes withdrawal after the existing writer offer and health check
at each full grant. Discard its private answer and unwind the normal owners.
The delivery check needs no reacquisition after terminal detachment.
With an active guard and execution checks, a granted reader can also
withdraw while waiting for initial shared file access. This optional
backoff follows lane selection and collects no snapshot during a wait.
It preserves ordinary FIFO admission and scan gate reacquisition.

### Complete scalar scan steps

Count each reached inline TEXT candidate (including a rejected value),
dense range step, complete identity row and checked dense filter source
toward the same 8,192-step grant. Count a row consumed by OFFSET before
continuing. A terminal FETCH or earlier failure retains its usual priority.
Keep the matcher and transient cell visitors inside a single step.
After their return, scratch values are private and the only remaining
source references are the lane's immutable checked frames and owner pin.
Preserve encounter order, the exact accumulated work and output prefix.
A scan using the opt-in execution guard samples it even when the writer
bit stays clear. A poisoned owner observed at gate reentry has priority.

Admission costs O(1) per settled step, O(1) extra memory and no further
page transfers for the guard itself. Charge each reached lock reacquisition
and its scheduling delay separately. For S steps there can be at most
floor(S/8192) offers on a fresh counter, plus the ordinary terminal handoff.
A declined optional shape still pays its visited steps before fallback.
Point probes, bulk constructed windows, private sorting, detached result
work and parallel batches retain their distinct boundaries. One step can
still take unbounded wall time. Compare all-hit and excluded text rows,
offset-only visits, late rejection, stopped readers and exact retained
results across concurrent publication.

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
admitted call constructs no FIFO waiter. No worker, internal job, polling or
broadcast is needed for lane admission. Clients waiting for a lane retain no shared file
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

## Cooperative staging of relational inputs [I]

For GFS-PARALLEL-001 and GFS-TX-001, refine the source transition of
[paged joins](v3-paged-joins.md) under [ADR 0111](../../adr/0111-v3-terminal-scalar-read.md).
Start with one healthy file owner, a lane, shared access, one pinned epoch,
no transaction overlay and an empty statement step counter. The synchronous
relational call borrows the caller's gate until return. Direct internal calls
without a gate and statements with private replacements retain full access.
The guards are in `read_paged_select` in `src/core/database.cpp`.
`run_paged_query`, `PagedJoinSources::materialize` and `finish_scan_step` in
`src/execution/executor.cpp` own the synchronous transfer and step boundary.

| State and guard | Action | Successor |
| --- | --- | --- |
| Staging a named source | Complete a checked cursor read and the entire private append, including any promotion, row identity and scratch writes. End the transient cell stream borrow. | One settled row. An earlier failure rejects immediately, before any scheduling observation. |
| Projecting an independent range or scanning ranked input | Finish a successful live cursor step. Settle order, membership, retained coordinates and every selected private append before the observation. A filtered live row has no append. | One settled visit. A failed or declined step takes its existing failure or ordinary fallback first. |
| Walking an ordinary unindexed JOIN product | Finish the eager predicate, release evaluation pins, then finish emission and preservation marks for a match. Keep only source owners, ordinals and private state. | One settled candidate, including a rejected pair. A predicate or emitter failure takes precedence over suspension. |
| Building the right key order | Settle key capture and the private ordinal store for an admitted row, or finish rejecting the NULL key. | One settled build visit. Comparator and permutation operations run under continuous access. |
| Probing the completed key order | Account for a settled match after the ordinary emitter and any right preservation mark. Count a probe without a match after any left extension. | Every duplicate is settled individually, including those from a cached run. No re-probe, duplicate mark or repeated work charge. |
| Finishing a RIGHT or FULL walk | Settle each preserved-right check after any required NULL extension. | The original matched bitmap and ordered suffix remain authoritative. |
| Replaying an admitted eager preview | After the total predicate debit, settle one retained equality candidate after the range check and any required pair emission. A window with no retained candidates settles once for the left probe, including a run eliminated by a checked residual endpoint. | Both rejected and emitted candidates count. A nonempty range has no extra step at its end. A failed preview makes no scheduling advances. |
| Walking a dependent relational operand | Keep the left correlation frame and private right bag alive. Finish every visited pair, including predicate checks and emission, before sampling. Count an empty right invocation after its optional outer extension. | No invocation or correlation replay. |
| Building ordinary relational GROUP BY membership | Settle one staged input ordinal after its WHERE result and, on selection, the complete group update including any cached comparison debit, bucket or member change and proof update. Finish a filtered visit after the predicate alone. | A checked failure prevents settlement for that ordinal. A group can have any number of already settled members. |
| Ordering a relational window permutation | Resolve two owned encounter ordinals, finish the whole key comparison and its tie decision. Release all scratch and cell borrows before the offer. | Settle one successful sort decision. A failed comparison has no offer. |
| Assigning relational window ranks | Once per encounter ordinal and distinct specification, complete all reached key comparisons and rank stores. For a keyed specification also record the predecessor before the grant. For an empty specification store its ROW_NUMBER before the grant. | Each fully assigned ordinal settles once. A failed read, comparison, debit or store unwinds before the observation. |
| Settled step | Count once per admitted boundary across the statement. Apply the scalar demand and observer rule every 8192 steps. | Continue under the shared gate or suspend with every cursor quiescent. |
| Suspended | Keep the lane, epoch, cursor positions, budgets, operator credits and staged prefix. Touch no file, binding or registry state until shared access returns. | After reacquisition resume the same walk if healthy. Poison rejects with `indeterminate` before the next read, including the end probe. |
| End or failure | Retire private sources and release ordinary statement ownership on return or unwind. | A complete staged source or the first reached failure, with no partial result delivered. |

Each retained schema or dense source view keeps its cursor-owned immutable
backing. Private intermediates may keep their ordinary borrows because
the synchronous caller retains their owners and runs no callbacks while
suspended. A later source opens on the same registered epoch.
Competing publication cannot invalidate the old pages. Never rebind to the
latest root or retry an append. No page transfer, work debit or row copy is
added. For R completed cursor visits across attempts, C completed ordinary
or prepaid pair visits, B completed right builds, H indexed hits, U missed
probes including empty prepaid windows, T preserved-right visits, Z empty dependent invocations,
W completed rank ordinals, J window sort decisions across specifications
and G completed ordinary group input visits, define
S = R+C+B+H+U+T+Z+W+J+G over the visited prefix. The grant costs O(S) checks, O(1)
space and at most floor(S/8192) further shared acquisitions. Count
shortcuts, speculative window construction, speculative tuple preparation,
other sorting, search comparisons and parallel batches consume no such steps.
Long private work, scheduling and I/O still have unbounded elapsed time.

The synchronous keyed matcher has only an ordinal, a copied key or a
row descriptor identifying a private source. The checked right iterator
converts to an owned ordinal before emission. No sorted scratch page cell,
right key stream or point read is active at suspension. The ordinary and
cached loops consume the equality visit immediately before pair admission.
The terminal miss stays after the last pair. Keep the match run, work prefix
and right extension bits in place while suspended. A subsequent comparison,
charge or storage access can run only after the health guard. A writer can
change scheduling, never the active key permutation or retained page owner.
The join ordering callback and speculative preview retain uninterrupted
authority through return. No worker borrows a gate or counters. A failed
parallel batch completes its ordinary acknowledgement before scalar replay.

The [overlap fixture](../../../tests/concurrent_writer_fault_tests.cpp)
must isolate a single hot key with repeated right matches and two short
operands. Include a completely rejected prepaid residual. Verify poison
before the next private read and publication before old-root completion.

An admitted empty probe keeps only private range indexes, input owners
and the registered root. After its settled boundary resume at the next
left ordinal, without retrieving a right position, replaying the predicate
or charging a cell. Any grant error unwinds outside the speculative catch.
Health at reentry precedes checked execution withdrawal. An earlier
preview refusal retains the ordinary first-error path. One empty window
represents one visit regardless of the Cartesian product. For an isolated
oracle, stage 4,160 source visits then project 4,096 left and 128 right
rows from the same materialized owner. Establish zero retained candidates
before the first 8,192-step pause. Verify both a missing key run and
disjoint range pruning under explicit admission, with publication plus
withdrawal and a poisoning outcome. This tests a work boundary without
claiming a duration bound.
The [relational fixture](../../../tests/relational_integration_tests.cpp)
must cover matched-right multiplicity and both NULL-extension tails.

A projected step borrows only the caller's row or scratch cells after the
checked read. A suspended private range candidate remains unpublished.
A declined attempt leaves the scheduling counter advanced by its settled
visits. Replay starts with the original logical work. Owner poison on
resumption always escapes the speculative ranking handler before any
fallback or cache installation. Keep its error code even if diagnostic
allocation fails. During a nested walk every correlation frame and private
spool stays owned by the synchronous caller. Slots refer to encounter
ordinals. No speculative comparator, live predicate pin or worker callback
may cross the release. A terminal pair error precedes the scheduling step, and an
outer extension still follows the complete inner walk.

Verify both row encodings and a second source bound before a pause. Force
a commit and a reclamation attempt at the boundary, then require old-root
results in encounter order, the fresh successor on the next statement and
safe lane reuse. Check poison, append failure at the boundary and unchanged
logical work and diagnostics with a declined projection. Use the
[overlap fixture](../../../tests/concurrent_writer_fault_tests.cpp) to
exercise self joins, wide derived ranges, poison during speculative ranking
and arithmetic JOIN predicates with both inputs too short for a scan pause.
Native race and paired writer-wait measurements remain open.

### Settled relational window ordinals

The synchronous SELECT keeps the [ranking state](sql-ranking-windows.md)
and, for a paged relational input, the same statement source holder as a
JOIN. The latter already owns the lane's registered immutable epoch and
borrows the caller's active scheduling gate. Keep row staging, scope,
source owners, rank arrays or private checked cells, group coordinates
and the private permutation live through every grant. A sequential sort
can keep its current stack, positions, private proxies and moved ordinals.
Each proxy contains only a private owner and position. Convert both arguments
to owning ordinals before comparing. Return from the full key comparison,
destroy its scratch and settle ties by encounter ordinal. Hold only the
decision in the ordering callback while offering access. The caller must
regain the gate before returning that decision to the sort. A failure
abandons the partly rearranged permutation through normal unwind.
For assignment, finish peer comparisons and every reached slot write first.
No live input cell borrow, page operation, file metadata access, key
evaluation or worker task participates in either release.

Resume inside the same sort or at the next ordinal or specification.
Health precedes optional withdrawal. Discard all private coordinates and
results through normal cleanup on failure. Paths without a paged relational
gate make no ownership transition. The detached scalar tail, input
gathering, permutation population, individual key visits, final projection,
private output ordering and parallel batches acquire no new boundary.
Consequently one wide comparison or checked page operation can still delay a
writer. No wall-time fairness or performance bound follows.

In the overlap fixture use a fresh 4,160-row named source, one lane and
an explicit derived operand. With keyless ROW_NUMBER first in specification
order require exactly 4,032 complete assignments and zero sort decisions,
both for resident values and for enough additional slots to force pages.
With ordered specifications alone require 4,032 complete sort decisions
and no rank store. Count via thread-local nonblocking fault observers.
Force durable publication with
the predecessor retained, then test old-root completion, checked stop and
poison before any later native read. Preserve the existing timeout and
reuse checks. Native race and writer-wait observations remain separate.

### Settled relational grouping input

The ordinary membership builder in `execute_select` scans a synchronous
paged relational source. The active statement scope supplies the same
source holder, registered generation and gate as its rank evaluator.
The [owner admission](../../../src/core/database.cpp) supplies no gate
for an overlay. A resident catalog and the detached scalar tail never
enter the paged relational handoff.

The caller owns the staged input, lookup map or private page index,
scratch files, aggregate evidence, correlation frames and budget. A
completed ordinal has returned from residual matching and every reached
comparison, insertion, representative update, count or member link
transfer. A signed scratch value may persist privately. No pointer to
that value or to an input cell, predicate callback activation, active
tree traversal or pending page operation crosses the boundary. Lookup
witnesses store only private map node identities or page ordinals and
their ordinary generation and comparison charges. Publication cannot
reorder or invalidate private groups.

Resume on the same input at its next ordinal. Abandon private groups on
poison or requested checked withdrawal before any further operand use.
An earlier predicate or group error wins, even at the grant threshold.
Existing health precedence applies on reacquisition. Named source staging
and grouping the retained bag are distinct reached visits. Terminal group
proofs, global aggregates, final group traversal, HAVING, projection, map
comparators and parallel batches retain their earlier boundaries. This
change adds no scheduling step inside any of them. One expensive
comparison or later aggregate can still delay a writer.

Use the existing overlap fixture with one fresh 4,160-row source and
one derived operand. Require old-epoch completion on a repeated key after
publishing a changed last key. Exercise a filter rejecting every row under
checked withdrawal. For a ranked GROUP BY make the next input after
4,032 successful group visits fail arithmetic. Poison while suspended and
check health before that comparison or any ranking visit. Keep timeout,
reclamation and lane reuse checks unchanged. Compare against the same
undisturbed division diagnostic. Timing qualification remains open.
