# Parallel work admission in the engine

- Prior contract for GFS-PARALLEL-001 and the SELECT and consolidation pilots.
- Authorities: [engine ownership](engine-concurrency.md),
  [concurrency contract](../concurrency-v1.md), and
  [ADR 0007](../../adr/0007-macos-first-platform-boundary.md).

`M = (Q, D, Σ, →, Q0, Inv, Out)` has `Q = {Unstarted, Creating, Ready,
Admitting, Running, Joining, Returned}` and `Q0 = {Unstarted}`. Data state
includes the database owner, configured worker limit, joinable executor owner,
batch admission state, borrowed inputs, output destinations and caller.

Modes are serial, existing per-table parallel consolidation, optional batched
consolidation across tables, and optional parallel SELECT materialization.
The same `max_workers` value bounds every admitted batch, including its caller.
Options are fixed on a successful open. The optional modes are initially disabled
and require explicit selection by the application.

| State and guard | Transition and outcome |
| --- | --- |
| Open in any mode | Validate the worker limit using the existing rules. Start with no executor and retain the selected flags in the database owner. |
| Serial or below an operator threshold | Run the existing serial operator without creating a pool. |
| Eligible operation, no executor | Under the executor initialization mutex, create at most one pool. Installation succeeds once. On failure there is no newly installed pool and the operation handles the checked resource outcome according to its own model. |
| Eligible operation, executor exists | Borrow the stable pool while retaining the database owner. Release the initialization mutex before attempting a batch. |
| Idle pool admits batch | Provide only live borrowed inputs and disjoint writable outputs. The pool performs bounded indexed work with the caller and joins started work before returning. |
| Busy pool rejects batch | Receive `busy` before any callback begins. The operator may execute its serial path with the original inputs. |
| Joined success or error | Consume completed outputs only on success. Release any private output on failure. No worker accesses these borrows after the call returns. |

The pool is shared by SELECT and consolidation. Initializing it neither acquires
the commit mutex nor changes a database generation. A transaction retains its
catalog and database owners through a synchronous SQL call. SELECT workers
read immutable or thread-confined snapshot data. Consolidation workers consume
disjoint elements of a private candidate. Only the caller may enter publication
after joining all work. The original writer authority determines the outcome
of concurrent commits.

The worker limit applies to one admitted batch per database. Other caller
threads can run serial fallbacks at the same time. Multiple databases can each
have a pool. The engine supplies no process-wide CPU budget, FIFO fairness or
scheduler-independent latency guarantee. The initialization mutex can block only
around creation and retrieval. Existing worker-completion guarantees and access
lifetimes remain obligations at each call site.

Prior review checks the ownership transfer at creation, the lifetime of the
borrowed pool across SQL and consolidation, release of the mutex before batch
execution, and one shared pool without a second persistence or visibility
authority. Witnesses should cover serial and eligible admission, unchanged SQL
results and errors, concurrent callers, and deterministic busy fallback. A
passing witness does not discharge general C++ memory-model or liveness proofs.

`detail::acquire_executor` implements the initialization transition. SELECT
materialization and `Database::consolidate` use the returned pool only while
their transaction owns the database. The [native campaign](../../../engineering/evidence/parallel-engine-local-2026-11-29/README.md)
records the bounded witnesses and workload measurements.
