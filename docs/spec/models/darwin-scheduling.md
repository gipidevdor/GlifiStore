# Bounded Darwin scheduling experiment

- Status: prior contract reviewed on 2026-11-30 before implementation.
- Authority: [Apple-only product direction](../../adr/0029-apple-only-product.md),
  [C++23 ownership and error policy](../../development/cpp23-policy.md).
- Scope: a private native adapter and opt-in measurement tool; no production
  scheduler, SQL, transaction, persistence or recovery behavior is changed.

## State, ownership and modes

The tool owns immutable deterministic integer input, disjoint chunk outputs,
one retained production `ParallelExecutor`, invocation records and exact expected
values. States are `arguments`, `prepare`, `warm`, `measure`, `verify`, `emit`,
`complete`, `rejected`. Scheduling modes are caller-only sequential execution,
the existing bounded pool, and the private Dispatch adapter. Each timed invocation
uses identical input, chunk boundaries, arithmetic and output ownership.

The Dispatch adapter borrows a function and opaque context synchronously. Its
stack owns a bounded atomic work counter, cancellation and first-exception state.
For a nonempty invocation the caller executes index zero first. If work remains,
up to the admitted worker limit run dynamic work loops through `dispatch_apply_f`
with automatic queue selection. Worker limit one stays on the caller; zero items
require no callable. Native callbacks never allow a C++ exception across the C
boundary. All callbacks finish before the adapter examines failure or returns.

Caller-first completion is an explicit scheduling difference: the pool can overlap
its caller work with already posted workers, whereas this adapter starts Dispatch
after index zero. The adapter does not implement the pool's shared-owner overlap
admission, worker-channel protocol or dedicated worker lifetime. It is not a drop-in
replacement and does not claim the caller participates concurrently with Dispatch.

## Guards and transitions

| Guard and event | Effect and outcome |
| --- | --- |
| Invalid CLI, worker budget outside 1..16, or sample count not odd 1..9 | Reject before measurement or output samples. |
| Adapter item count above 1,000,000, invalid worker budget or missing nonempty callable | Return a checked error without callbacks. |
| Valid empty adapter batch | Return success without calling Dispatch or the callable. |
| Preparation | Generate at most 524,288 eight-byte input values and 128 eight-byte output cells; create the pool once and report its construction separately. |
| First adapter batch | Report the first bounded adapter call separately, including its work and any runtime initialization; this is not queue construction or proof of a cold OS runtime. |
| Warm | Execute and verify each mode once per fixed workload before collecting samples. |
| Measure | Rotate the three modes through six fixed permutations; time one complete synchronous invocation with a steady clock. Output reset and result verification stay outside timing. |
| Verify | Check every output against the independent closed-form sum for the periodic fixture and current salt; reject on any API error or mismatch. |
| All workload samples verify | Emit raw per-invocation records and descriptive mode medians; never emit a winning performance threshold automatically. |
| Callback throws | Cancel further claims, retain the first captured exception, quiesce all callbacks and map allocation to `limit`, other callback errors to `execution`. If diagnostic text cannot allocate, retain the selected error code with empty text. Already written cells remain written. |
| Tool error or allocation failure | Emit a diagnostic, return nonzero and release owners; do not report the current unverified workload as successful. |

## Reviewed invariants and refinement obligations

- **SCHED-1:** on successful invocation each admitted index executes exactly once.
  Disjoint outputs prevent data races; the input and callable context remain live
  and unchanged until completion. The callback must synchronize other shared state.
- **SCHED-2:** at most `worker_limit` callbacks run concurrently within one adapter
  call. Dispatch decides actual threads and placement. Separate or nested calls
  have independent budgets; no process-wide thread or fairness bound is claimed.
- **SCHED-3:** native completion and an acquire observation of lane acknowledgements
  precede reading callback output and exception state. No callback retains stack
  context after return; error-string construction can still allocate.
- **SCHED-4:** all modes perform the same bounded integer work. Exact oracles use
  closed-form periodic sums, independent of the callback reduction. Unsigned input
  and intermediate values stay below their representational ceilings.
- **SCHED-5:** setup, first use, warm and timed sample populations remain separate.
  Instrumented or nonoptimized builds supply correctness evidence only. Raw timing
  alone does not qualify energy use, p99, steady-state throughput or query speed.

Review maps bounded atomic claims and disjoint cells to SCHED-1/2, native callback
containment/completion to SCHED-3, the shared callback and closed-form verifier to
SCHED-4, and separate setup/sample records and build eligibility to SCHED-5.
Self-tests must witness empty/invalid/maximum inputs, exact-once execution, caller
participation, lane caps, exception classification and quiescence. Sanitizers add
bounded memory/race evidence; passing checks are not an exhaustive schedule proof.

[Apple's apply contract](https://developer.apple.com/documentation/dispatch/dispatch_apply)
requires completion before return, and its [loop guidance](https://developer.apple.com/library/archive/documentation/General/Conceptual/ConcurrencyProgrammingGuide/OperationQueues/OperationQueues.html)
warns that scheduling cost can exceed useful work for small iterations. Compare
measured work sizes before selecting a runtime backend. Database commit authority,
write conflicts and WAL serialization are outside this experiment.
