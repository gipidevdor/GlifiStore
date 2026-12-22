# Shared operator memory and spill authority [P]

- Proposed refinement of `GFS-FINAL-PAGED-HTAP-001`, `GFS-OPT-001` and
  `GFS-PARALLEL-001`.
- Composition [worker ownership](engine-concurrency.md), [paged SELECT execution](v3-paged-select-execution.md),
  [paged statement results](v3-paged-statement-results.md) and
  [logical work proposal](relational-logical-work.md).

The implemented operators use bounded page windows, private paged row
owners, per-operation limits, and bounded cache lanes. A shared operator
memory authority would make optional resident working storage compete
within a database-wide admitted budget. Reservation failure permits a
defined paged strategy when its own input, output and spill bounds hold.
It does not reduce the admitted SQL row, cell or value limits merely
because a resident representation is unavailable.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Operator or worker batch preparing a finite shape | Measure checked persistent, resident optional and private staging ownership separately. Request credit before allocating resident pages or cells. | Exact bounded reservation, or admission to a separately checked spill strategy. |
| Resident owner constructed | Associate the reservation with its actual owning buffer, generation and lifetime. Release only after the final borrow or worker acknowledgement. | Shared authority accounts for retained and active bytes once. |
| Resident pressure, spillable owner with no borrowers | Prepare and validate paged output privately. Replace the resident owner only after its complete spill succeeds, then release its credit. | Identical values, order and failure/state contract. A failed transfer preserves the preceding admitted owner. |
| Immutable page or segment pinned by an operator | Keep the exact owner and its charge until the read retires. Unrelated safe owners may be selected for eviction. | No eviction of borrowed data or resurrection of an expired owner. |
| Multiple operators or readers admitted | Partition independently checked work into bounded requests. Never block on another credit while retaining a conflicting worker acknowledgement or holding an I/O callback lock. | A bounded execution or the documented physical-resource outcome. |
| Operator completion, cancellation or failure | Retire all callbacks and borrows, close private scratch, and release the exact reservation. | Owning SQL result or the existing failed-statement outcome. |

Credit accounting must include capacity, not only logical payload. Work
buffers that coexist during a spill, merge or ownership transition have
separate reservations before the transfer begins. Credits for persistent
storage I/O, decoded values, joined coordinates, sorting, hash partitions
and result ownership are independently bounded. Shared immutable ownership
counts one retained allocation while each live borrow has a bounded
participant/pin credit. No accounting structure is proportional to the
logical catalog size without an admitted paged representation.

The synchronization order places admission before owner construction and
never holds the credit mutex across allocation, I/O, callback execution,
join or worker acknowledgement. A failed speculative resident admission
adds bounded preparation before spill/fallback and cannot consume logical
SQL work or alter the first reachable SQL error. Physical-resource limits
have their own client-contract order. A proof must account for both paths
at the largest admitted input and for simultaneous retained snapshots.

Qualification must include several concurrent analytic queries and mixed
writers, with just-below, exact and above-resident budgets, skewed hash
partitions, malformed or failed scratch I/O, cancellation and old pinned
epochs. Record end-to-end throughput, tail latency, resident and scratch
peaks, live reservations, and time to the first completed result. The
current completed-statement `QueryPages` ownership contract remains in
force. A public streaming cursor needs a separate late-error, cancellation
and snapshot-lifetime model.
