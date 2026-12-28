# C++23 concurrency and ownership v1

This contract covers the bounded primitives and the current whole-catalog engine.
[ADR 0003](../adr/0003-cpp23-concurrency.md) records the publication decision.
[Client semantics](client-semantics-v1.md) remain authoritative for SQL, transactions
and returned values. [V3 storage](storage-v3.md) defines persistent commit outcomes.

## Engineering profile

Implement runtime code, build tools and native tests in C++23 under the
[mandatory source policy](../development/cpp23-policy.md). Recoverable operation
failures must use `[[nodiscard]] Result<T>` / `std::expected`; this does not require
infallible value/accessor helpers to return an error container. Express supported
generic inputs with concepts and type constraints. Use RAII for resource ownership,
move-only handles where ownership is unique, and const views for borrowed reads.
A move must leave its source in the specified valid state. Avoid copying owning
strings or catalogs just to validate or inspect them.

Every concurrent component must state endpoint ownership, permitted overlapping
operations, object lifetime, memory ordering, resource budgets and failure behavior.
A const function or callback alone does not prove thread safety. No data race,
invalidated reference, signed overflow or other undefined behavior is permitted.
Use checked arithmetic at size and offset boundaries. Declare `noexcept` only when
all permitted operations satisfy it; a nonthrowing move can still block.

State progress at the smallest supported scope. Record native `is_lock_free()`
results for atomic representations used by the campaign. Do not infer the progress
of an entire API from one atomic field, from the absence of an explicit mutex, or
from a nonthrowing signature. CPU speed, bounded wall-clock completion and fairness
are separate properties with no current guarantee.

## Ownership and admission summary

| Component | Ownership and overlap | Bound and progress scope |
| --- | --- | --- |
| `SpscQueue<T, Capacity>` | One producer, one consumer; endpoints quiescent for destruction or reassignment | Fixed payload storage; constant cursor work per attempt; native index atomics checked separately |
| `ImmutablePublication<T>` | One serialized publisher; concurrent acquisition; immutable shared snapshot values | Database uses 128 acquisition slots and 16 validation attempts; `busy` on exhaustion |
| Database readers | Shared database state, separate thread-confined transactions | Pin acquisition and in-memory SELECT evaluation proceed without the commit mutex. Durable SELECTs admit a bounded private cache lane and shared file ownership. |
| Database writers | One writer authority and private transaction working state | Serialized dependency validation, merge and publication. Durable writers can release shared/exclusive file access during an admitted immutable-root transport. |
| `ParallelExecutor` | One admitted batch; owned workers, borrowed callback batch until completion | Bounded participants; blocking control plane; busy before callbacks |

The 128 publication slots limit simultaneous pin-acquisition handshakes, not active
transactions. A successful pin transfers lifetime protection to a shared pointer
and releases its hazard slot. Older whole-catalog values may remain alive while
transactions or other shared owners retain them.

## SPSC ownership transfer

The queue has a compile-time capacity of at least two elements and one additional
internal slot to distinguish full from empty. Producer and consumer cursors wrap
within the backing array; correctness does not depend on monotonic integer overflow.
Queue construction, destruction and changing endpoint ownership require both
endpoints to be quiescent. Two producers or two consumers are unsupported.

`try_push(T&&)` returns false when full without moving its argument. A successful
push move-constructs one slot, then publishes the cursor with release ordering.
`try_pop()` returns an empty optional when empty; otherwise it move-constructs the
result, destroys the consumed slot, then releases that slot for producer reuse.
Acquire loads pair with these releases so no endpoint reads or overwrites a slot
still owned by the other endpoint. FIFO and exactly-once ownership transfer apply
within the single-producer/consumer contract.

Payload move construction and destruction must be nonthrowing. No payload copy or
queue storage allocation occurs during transfer. Payload code can itself perform
arbitrary work, so its progress is outside the native index atomics' claim.
`is_lock_free()` reports those atomics at runtime; the compile-time
`is_always_lock_free` reports the target library's index-atomic property. The queue
does not spin, sleep, grow, overwrite a full slot or choose a caller retry policy.

## Immutable snapshot publication

`prepare` returns `Result<Prepared>` and requires a non-null immutable shared value.
It returns `invalid_argument` for null input and maps node-allocation failure to
`limit`. Constructing the error itself can still allocate. Successful preparation
must precede the commit durability boundary. The move-only prepared token either
transfers to publication or destroys its unpublished node. Preparation is independent
of publication; the publisher must serialize publication and writer inspection
against other publisher operations.

Acquisition scans at most 128 slot claims in the database configuration. It returns
`busy` if every slot is claimed. A claimed reader performs at most 16 rounds of:

1. Load the published node pointer.
2. Publish that pointer in its hazard slot.
3. Load the published pointer again and compare it with the address in the slot.
4. On a non-null match, copy the immutable shared owner through the pointer
   from the validating load and release the hazard on return.

All publication, claim and hazard accesses are sequentially consistent. A changed
pointer causes another bounded attempt; an exhausted attempt budget returns `busy`.
An uninitialized publication returns `closed`. These outcomes never fabricate a
default or empty committed catalog.

Publication exchanges the node pointer and retires the old node. Reclamation scans
hazards and retains protected nodes in fixed storage of 129 retired-node positions
for the default configuration, including the slot needed by the current exchange.
The shared owner copied by a reader keeps the catalog alive after its node is
reclaimed. Publisher inspection and retirement diagnostics require serialization.
No operation may overlap publication-object destruction; returned snapshots can
outlive that object.

The pointer exchange is the visibility point for one complete new generation.
Publication performs no allocation, but reclamation can run destructors and free
memory. `metadata_is_lock_free()` reports only the publication, claim and hazard
atomics. Shared-pointer operations, value destruction and complete pin/publication
operations have no formal lock-free guarantee.

## Database publication and failures

In memory, the commit mutex serializes dependency comparison, preparation
and publication. Durable writers retain a writer mutex throughout the
operation. The file gate can serve shared SELECTs during private planning
of bounded individual commits on their exact current owner and during an
[admitted transport window](models/v3-durable-read-overlap.md).
The [verified backup](models/v3-verified-backup.md) retains the writer mutex
and reopens this gate after source settlement for the rest of the copy.
The owner prepares the successor before committing
persistence. In memory, a matching generation can use the private catalog
with a metadata restoration guard. A stale disjoint writer builds a private
merge. In file mode the writer prepares changed table roots against the
current checked catalog and publishes the successor epoch after the V3 commit.
The committing transaction is thread-confined and preserves immutable owners
through both paths.

A known persistence rejection leaves the prior published generation intact and
retains the transaction's private working state under the existing retry contract.
After successful persistence, publication consumes its prepared token, and the
mutable transaction owner is released. No published generation is subsequently
mutated. An indeterminate persistence result marks atomic database health as
poisoned and requires reopen/reconciliation rather than blind retry.

Database open requires lock-free native publication and health metadata on the
selected target, or returns unsupported. New transaction acquisition checks health
before and after pinning. An operation observing poison returns the specified
indeterminate error. Operations already running are not forcibly cancelled; a
concurrent error does not retroactively retract a previously returned result.

Snapshot acquisition uses immutable publication without acquiring the commit
mutex. A begin operation overlapping writer I/O can pin the previously
published generation. File-backed SELECTs acquire one cache lane and then
shared file ownership before using the checked file authority. A durable
autocommit SELECT takes its publication pin there, under the shared gate.
An explicit transaction uses its earlier pin even across intervening commits. A transaction keeps that pin across statements and
writing transactions validate table dependencies at commit.
[Concurrent writers](../adr/0013-concurrent-table-writers.md) ·
[Durable snapshots](models/v3-durable-sql-snapshots.md) ·
[Scalar scan and result handoff](../adr/0111-v3-terminal-scalar-read.md) ·
[Concurrent V3 SELECT](models/v3-concurrent-select.md) ·
[Optional SELECT withdrawal](models/bounded-read-withdrawal.md) ·
[Durable read overlap](models/v3-durable-read-overlap.md)

## Read and mutation ownership

An in-memory SELECT borrows a const pinned catalog and stable delta or
column storage. File-backed evaluation uses the retained epoch and any
transaction-private table overlays. Checked cursors and private row owners
keep their borrows within evaluation. Own the returned rows or the completed
page reader independently of the transaction and the file pin.
[Paged statement results](models/v3-paged-statement-results.md)

Validation borrows existing values. UPDATE evaluates and coerces all assigned
expressions against the original row before moving the prepared values into that
private row; an earlier assignment must not change a later expression's input.
The surrounding candidate state is published to the transaction only after the
whole statement succeeds. An invalid later row or expression preserves the prior
transaction state. These changes do not alter NULL handling, numeric overflow,
parameter-count checks or execution-work budgets.

## Bounded parallel engine batches

`DatabaseOptions::max_workers` counts total participating threads including the
caller. Zero selects `max(1, min(hardware_concurrency(), 8))`; a hardware report of
zero selects one. One is serial. Values from two through sixteen select an explicit
upper bound. Values above sixteen return an invalid-argument error. The reported
hardware count is advisory; it supplies no wall-clock or dedicated-core guarantee.
The durable SELECT lane count uses the same fixed bound independently of
internal batch admission.
The existing `Database::open(path)` retains default options.

The database creates one executor lazily behind a separate initialization mutex.
It shares that executor between explicit consolidation, SELECT batches
and eligible private write preparation. Batch admission uses a single atomic flag attempt. A busy
result arrives before any callback begins, allowing the caller to continue
serially. Simultaneous callers and other database handles can still consume
CPU outside that batch's worker bound. One per-worker slot carries a borrowed
batch pointer. Readiness publishes the pointer and the worker's completion
orders slot reuse. Worker parking and callbacks have their own progress contracts.

The executor partitions task indices across the bounded participants. C++23
constraints require a nonvolatile callable object with const invocation for an
index and exact `void` return. A free function can be passed through a function
pointer or `std::ref`; a direct function-reference argument is rejected. A null
function pointer is invalid for a nonempty batch. The callable must support
concurrent calls for different indices and must not depend
on task order or participant identity. Captured mutable state requires independent
locations or synchronization supplied by the caller. Referenced batch, callable,
input and output objects stay alive until every worker acknowledges completion.
Reentrant admission cannot start another batch on the same executor.
Successful batches invoke every index exactly once. Batches are limited to
1,000,000 indices; larger counts return `limit`. A zero-item batch invokes no
callback, and a nonempty batch requires a valid callable. Callable ownership stays
with the caller, including on an admission error. The synchronous call borrows its
context through a static invocation trampoline without copying, moving or allocating
callable storage. Move-only captures are supported; an rvalue callable lives through
the enclosing full expression, and all worker accesses finish before return.

An admitted nonempty batch with one configured participant or one index runs on
the caller with a private index cursor. It posts no worker jobs and stops at the
first callback exception before starting another index. The same admission and
exception handling apply in both dispatch modes.

The first captured callback exception requests cancellation. Callbacks that have
not yet observed cancellation can still begin; all running callbacks finish before
the failure is returned. After quiescence, `std::bad_alloc` maps to `limit` and other
callback exceptions map to `execution` with a stable generic diagnostic. A failed
task index is not promised. When concurrent failures have different classes, which
class is captured first can depend on scheduling. No callback may access borrowed
batch storage after return. Wake and completion channels use atomic wait/notify. Completion
acknowledgements belong to the pool's workers and are sent only after each worker's
final batch access; they must not touch already releasable batch storage. Thread and park
coordination are blocking control operations, with no lock-free guarantee.
Destroying an executor requires that no batch call is in progress; destruction
stops and joins its workers before releasing their control state.
Caller-side callable construction, error construction and other standard allocations
are not declared nonthrowing. Complete translation of allocation exceptions at every public boundary
remains unverified; the Result contract is not an exception-free implementation claim.

Resident column construction assigns independent column outputs.
Each job copies values from its column of the stable base and delta rows.
The default admits one eligible table at a time. The optional
`enable_catalog_wide_consolidation` batches columns from all eligible tables
and joins every job before installing the segments. The caller commits once.
See the [catalog-wide consolidation model](models/catalog-wide-consolidation.md).
The default-enabled `enable_parallel_consolidation_ranges` fills disjoint row ranges
of tall columns when there are fewer columns than available participants. See
the [consolidation range model](models/parallel-consolidation-ranges.md).
The durable [paged consolidation model](models/v3-paged-consolidation.md)
also admits a logical row-backed placement that retains the checked prior
data graph without a column construction batch.

Optional `enable_parallel_queries` partitions the materialized input into row
ranges. The default cutoffs are 256 base rows and 4,096 base cells. An eligible
base uses up to four tasks per participant, capped at 64. Each task fills only
its own rows, keeping base then delta order. The caller runs SQL evaluation on
the joined result. Pool startup `busy` or `limit` permits direct borrowing. A
parallel preparation or callback failure discards the private result.
See the [SELECT materialization model](models/parallel-select-materialization.md).

`enable_parallel_select_scans` prepares eligible fixed-width result rows,
BIGINT predicate masks and exact count subtotals over borrowed rows. The caller
preserves SQL work accounting and consumes results after joining. See the
[SELECT output model](models/parallel-select-output.md) and the
[SELECT scan model](models/parallel-select-scans.md).

The [default admission model](models/default-parallel-admission.md) lists the
enabled schedules and their shape checks. The [V3 SQL publication model](models/v3-public-sql-publication.md)
governs the caller-owned file commit and recovery boundaries.

## Verification and remaining work

Trace normal, boundary, negative, ownership, cancellation and concurrency cases
to GFS-CONC-PUB-001, GFS-CONC-QUEUE-001, GFS-PARALLEL-001 and GFS-MOVE-001 in
[the project record](../../engineering/project.json). Retain exact platform,
compiler, native atomic results and sanitizer commands. Distinguish controlled
barrier tests from stress schedules, and ASan/UBSan from race-detector evidence.
Passing stress tests do not prove every interleaving or starvation freedom.

Adversarial slot/retry-budget schedules, allocation-failure matrices, aggregate
snapshot-retention bounds, formal exploration and a complete platform/race campaign
remain open until specifically evidenced. SQL output order and concurrent winners
are not made deterministic by these primitives. Parallel consolidation does not
change numeric reduction order because it builds columns rather than SQL aggregates.
This contract establishes no CPU-performance or comparative speedup claim;
matched benchmarks are required. All full-product and assurance gates remain open.
