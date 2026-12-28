# Bounded public SELECT withdrawal [I]

Refines the existing bounded reader requirements and the [shared reader protocol](v3-concurrent-select.md).
Decision [0115](../../adr/0115-bounded-read-withdrawal.md). Scope is one
autocommit `Database::query_with_admission` of text or immutable syntax with
fresh positional cells. A borrowed `ReadAdmission` holds a steady clock
deadline and a stop token. The original APIs keep their ordinary rules.

| State and guard | Action | Next outcome |
| --- | --- | --- |
| Missing or observed unhealthy owner | Preserve normal closed or indeterminate outcome. | No acquisition. |
| Healthy, request already stopped or expired | Check stop first, then a finite monotonic deadline. | Cancelled or timed out before parsing and registration. |
| Ordinary parse, health or admission failure reached | Keep ordinary first failure. | No new SQL effect. |
| Memory owner | Use the ordinary owner pin and syntax guard. Check admission once more before statement evaluation. | Run on the same pin or discard it. |
| Durable lane acquisition | Under the existing queue mutex check stop and expiration before taking a free lane or denying full capacity. | One private lane, ordinary busy, or withdrawal. |
| Native wait reports a system error | Restore the grant or remove the link under the mutex. | Report busy with a generic admission diagnostic covering both unavailable waits and capacity refusal. |
| Blocked, a queue slot remains | Construct wait resources before linking. Append one synchronous borrower with both neighboring links under the same queue mutex. | Sleep with neither epoch nor file gate. A stop-aware wait covers registration races. |
| Unassigned, stop requested or deadline reached | Unlink the exact node under the admission mutex. Correct both neighbors and the count. | Stop wins a simultaneous timeout. The next live reader keeps its predecessor order. |
| Handoff assigned before the waiter reclaims the mutex | The releasing owner unlinked and transferred the exact lane already. | The recipient first constructs its ordinary lease. A stopped or expired recipient releases that lane through ordinary handoff without acquiring a snapshot. |
| Gate obtained | Recheck health, then withdrawal before snapshot selection and evaluation. | First reached health failure, withdrawal, or ordinary statement execution. |
| Admitted, default | Drop execution guards. | Ordinary success or first error. |
| Admitted, `check_execution` set | Borrow the guards for the synchronous call. At each full durable scan quantum settle the current step, then perform the existing optional writer handoff. Reacquire the file gate and check owner health before sampling stop and deadline. Also sample when the gate stayed locked. | First reached error or withdrawal discards all private results. A healthy reader continues on exactly the original epoch. |
| Successful evaluation, execution guards enabled | Check stop and deadline again before returning the owned result, including after a detached tail, short lookup or memory evaluation. | Discard on withdrawal or return the entire result. A request after this observation loses the race. |

The opt-in guard observes every 8,192 completed cooperation steps across the
existing cursor, grouping and relational checkpoints. The counter includes
speculative scans. A cancellation or expiry reached in a speculative range
is terminal like poison. It cannot authorize ordinary replay. A prior
statement failure wins over the success-only delivery guard. A detached
reader never revisits file state. Private caches of completed, valid immutable
facts can survive a discarded answer. No row, key, work counter, snapshot,
worker or temporary file is handed to the caller on rejection.

For S settled cooperation steps this costs floor(S/8192) checks and one
successful delivery check with O(1) borrowed state. Memory queries and
uncooperative stages such as a private sort can pay the entire ordinary
cost and result destruction before withdrawal. The gate reference stays
on the synchronous coordinator. No worker or stop callback takes a file
lock on behalf of this check. There is no bound in elapsed time.

Verify cancellation while paused after a complete scalar grant, during a
speculative ranking and during a private join. Include simultaneous owner
failure, default admission continuing despite a late stop, healthy lane
reuse and unchanged committed rows.

Authorization never transfers to the requester through time or a stop flag.
The queue lock protects every stack link until it is unlinked. Waking a
borrower uses the ordinary direct handoff. On a thrown wait before assignment
unlink under the recovered mutex. After assignment each exit must return
the lane exactly once. Optional wait resource exhaustion maps to the native
limit before linking. A wake is a scheduling hint only. Health dominates
withdrawal when both are observed at a terminal check.

No statement, file metadata or persistent bytes change on withdrawal.
Ordinary scheduling adds O(1) link management. Opt-in withdrawal uses O(1)
scratch per waiter and O(W) bounded total for W queued calls. A stop with K
callbacks can itself incur O(K) notifications. Charge every spurious wake
and admission retry separately. A released lane costs O(1) per handoff.
Time under scheduler delay, lock reacquisition, synchronous I/O and work
after admission is not capped. Native I/O, writers and armed commits
remain under their existing completion rules.

Exercise already requested stop, expired deadline, positive grant, zero
queue ceiling, middle and last withdrawal, healthy replacement, publication
between grant and pin, simultaneous stop and handoff, poison and recovery.
No owner-wide cancellation bit, retry timer, SQL grammar or physical mode.
