# ADR 0003: Bounded C++23 concurrency and immutable publication

- Status: accepted; scoped local ASan/UBSan and TSan verification retained; qualification open
- Date: 2026-11-29
- Authority: maintainer request for C++23, explicit move ownership, lock-free primitives and parallel work
- Requirements: GFS-CONC-PUB-001, GFS-CONC-QUEUE-001, GFS-PARALLEL-001, GFS-MOVE-001
- Hazards: GFS-HAZ-001, GFS-HAZ-002, GFS-HAZ-005 in [the project record](../../engineering/project.json)
- Amends: [ADR 0001](0001-relational-htap-reset.md); preserves [ADR 0002](0002-sql-standard-determinism.md)

## Context

The relational prototype publishes immutable whole-catalog generations. Previously,
readers acquired the same mutex that serialized commit I/O, and SELECT copied the
visible catalog before evaluation. This added synchronization and copying to read
operations even when the selected generation was immutable.

Commit still needs one persistence authority, explicit ambiguous-I/O handling and
conservative whole-catalog writer conflicts. Removing synchronization from those
boundaries without a replacement proof would weaken the transaction contract.
Parallel work must retain all input and output owners until workers have stopped.
The selected contracts are specified in [concurrency v1](../spec/concurrency-v1.md).

## Options considered

1. Keep the shared commit mutex for readers. This gives a small ownership argument
   but blocks snapshot acquisition behind file I/O.
2. Use `std::atomic<std::shared_ptr<const CatalogState>>`. This offers direct shared
   ownership, but C++ does not require that atomic specialization to be lock-free.
3. Publish an atomic raw node pointer with bounded hazard protection, then copy a
   shared owner while the node is protected. This requires an explicit reclamation
   argument, fixed admission budgets and a single serialized publisher.
4. Replace the whole transaction/storage system with per-record lock-free MVCC.
   That is a separate architecture requiring record identities, conflict rules,
   recovery and garbage collection; it is outside this bounded change.

For parallel work, a bounded persistent executor avoids constructing a new thread
per column. A general unbounded task queue would introduce admission, ownership
and cancellation obligations unnecessary for independent consolidation columns.
The SPSC queue supplies one ownership-transfer channel per worker. Atomic channel
indices do not make worker parking, the executor or persistence lock-free.

The current executor refines each worker channel to one borrowed slot under
exclusive batch admission. The [worker model](../spec/models/engine-concurrency.md#worker-and-batch-transitions)
defines the readiness and completion edges that order access to that slot.

## Decision

Use option 3 for committed catalog publication. `ImmutablePublication` has one
externally serialized publisher, 128 acquisition hazard slots and at most 16
validation attempts per acquisition in the database configuration. Pointer,
hazard and claim operations use sequential consistency. A reader publishes its
hazard before revalidating the current node, and takes shared ownership before
clearing that hazard. Retired publication nodes use fixed-capacity storage.
Snapshot values can outlive the publication object; no publication operation may
overlap that object's destruction.

The commit mutex continues to serialize generation checks, persistence I/O and
publication. A prepared publication node and the next catalog's owning allocation
are established before persistence can commit. Publication after persistence
success performs no allocation. Reclamation may destroy values or deallocate
storage, so allocation-free publication is not an end-to-end lock-free guarantee.
Database open checks the native publication and health atomics' lock-free property;
unsupported implementations fail explicitly.
Preparation returns `Result<Prepared>`: null input is `invalid_argument` and node
allocation failure is `limit`. Preparing a node is independent of publisher state;
publication and writer inspection remain serialized.

Transactions keep private mutable working catalogs under shared ownership. Before
I/O, commit prepares a const shared view of that same candidate instead of copying
the complete catalog again. Transaction confinement prevents mutation during commit.
Successful publication releases the mutable owner, and no published catalog may
subsequently be mutated. A known persistence rejection discards the unpublished
prepared owner and retains private working state for the existing retry policy.

Readers acquire a shared snapshot and evaluate SELECT against a const catalog
without taking the commit mutex or copying the whole catalog. Delta-only SELECT
borrows rows for the duration of evaluation; result values own their storage.
Mixed column/delta reads still materialize where the current executor needs rows.
Validation borrows values, and UPDATE stages its assigned values before moving
them into a private row. Existing statement atomicity and simultaneous assignment
semantics remain required.

Provide a bounded SPSC ring with fixed storage and acquire/release cursor handoff.
Exactly one producer and one consumer own their respective endpoints. Payloads
must have nonthrowing move construction and destruction. The queue does not copy
payloads or allocate during transfer, and full rejection leaves the input unmoved.
Its native index atomics' progress property is reported separately from payload
code, allocation elsewhere and application retry policy.

Use a lazy per-database bounded executor only for independent columns during
explicit consolidation. `max_workers` counts the caller: zero selects at most
eight participants using the reported hardware concurrency, one selects serial
execution, and explicit values from two through sixteen bound total participation.
The executor serializes batch admission; a busy batch is rejected before callbacks.
Consolidation falls back to its serial path on executor contention. All column
work completes before the transaction can commit. No storage I/O is delegated to
the executor, and writer conflict rules remain unchanged.

Each column job copies the immutable base values it must preserve and moves delta
values from private transaction rows directly into its own output column. Container
shapes stay fixed while jobs access distinct value elements. All workers acknowledge
completion before the delta is cleared or a new base is installed. Failure discards
the private candidate and cannot alter a published snapshot.

Worker threads and callback inputs remain owned until the batch is complete.
The synchronous executor borrows a concepts-constrained const-callable context
through a static invocation trampoline. It does not copy, move or allocate storage
for that callable. Caller ownership, including move-only captures and temporary
functors, remains valid until all workers have acknowledged completion.
The first captured callback exception requests cancellation; it is translated into
a `Result` error only after outstanding work finishes and borrowed state is safe
to release. Allocation failure maps to `limit`, and another callback exception maps
to `execution` with stable generic diagnostics. Wake and
completion use atomic wait/notify; completion acknowledgements live in the pool's
worker objects and occur after each worker's final batch access. Parking and thread
coordination can block. A const-callable callback can still race through captured
state; its caller must provide independent outputs or appropriate synchronization.
Callbacks that have not yet observed cancellation can still begin. No deterministic
failed-task index is promised, and competing failures of different classes can
select different error classes according to scheduling.

## Compatibility and failure behavior

The `.gsdb` snapshot/WAL format, SQL subset, commit persistence boundary and recovery
rules do not change. The existing `Database::open(path)` call remains available;
an options overload selects the parallelism bound. Invalid bounds fail explicitly.
Active transactions remain thread-confined, and moving or destroying a Database
handle must not race operations on that same handle.

`Row::get<T>` now returns `Result<std::reference_wrapper<const T>>` for an exact
supported value type. Invalid indices and mismatched alternatives return
`invalid_argument` instead of throwing from `vector::at` or `std::get`. This source
API change requires callers to check the Result before accessing its borrowed const
reference. The wrapper does not extend value lifetime; no SQL or file bytes change.

A transaction beginning during another writer's I/O may pin the earlier committed
generation without waiting for that I/O. No reader sees the new generation before
successful publication. Resource exhaustion during the bounded acquisition returns
`busy`; it never substitutes an empty catalog. Indeterminate persistence outcomes
poison the database through atomic health state and still require reopen and
reconciliation. Health is checked before and after new snapshot acquisition;
already running operations retain the concurrency limits specified in the client
contract.

Rollback remains the release of private state. There is no format migration or
recovery-mode migration. Reverting this in-memory implementation can restore the
prior mutex path without transforming database files.

## Verification and traceability

- [Publication tests](../../tests/publication_tests.cpp) cover complete generations,
  pinned lifetimes, repeated replacement, bounded retirement and concurrent readers.
- [Queue tests](../../tests/concurrency_tests.cpp) cover full/empty behavior, FIFO,
  arbitrary-capacity wrap, move-only ownership and single-producer/consumer transfer.
- Parallel executor tests cover admission, exact task ownership, exception completion
  and worker lifetime; engine tests cover the integrated consolidation/snapshot path.
- [Catalog tests](../../tests/catalog_tests.cpp) compare const and mutable SELECT,
  parameter failures, owning results, staged UPDATE and unchanged state on failure.

The project record identifies the actual implementation and test files. Retained
platform evidence must distinguish ASan/UBSan, ThreadSanitizer, barrier-controlled
cases and scheduler-dependent stress. Tests that observe lock-free native atomics
establish that property only for their recorded target. Stress success is not an
exhaustive interleaving proof. No prior evidence is silently extended to this change.

The [local concurrency campaign](../../engineering/evidence/cpp23-concurrency-local-2026-11-29/README.md)
records the exercised configurations, outcomes, source hashes and remaining limits.

## Consequences and residual risks

The selected design removes the commit mutex from snapshot acquisition and avoids
several unnecessary catalog/value copies. Its additional obligations are hazard
reclamation, immutable alias discipline, bounded admission and batch lifetime safety.
Shared-pointer operations, allocation, destruction, thread scheduling and storage
I/O retain their own potentially blocking behavior. The whole database, query API
and complete publication operation are not claimed lock-free or wait-free.
Constructing the caller's callable or an error value can allocate; complete public allocation-error
translation is not yet verified, and no exception-free API guarantee is made.

Long-lived snapshots can retain complete catalog generations; hazard-slot bounds
do not bound their aggregate memory. Per-record MVCC, background consolidation,
parallel SQL operators, deterministic schedule replay, formal state exploration and
platform-specific race/durability qualification remain open. All assurance gates
remain open.

Any advantage over another engine is a benchmark hypothesis. Compare
matched datasets, indexes, durability, isolation, memory budgets, hardware and worker
counts before assigning a numerical speedup. This decision supplies no CPU-performance
guarantee or performance forecast.
