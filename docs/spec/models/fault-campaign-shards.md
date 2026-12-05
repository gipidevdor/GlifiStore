# Snapshot fault campaign scheduling

- Status [I] reviewed before implementation
- Requirements GFS-FAULT-001 and GFS-VERIFY-001
- Authorities [fault model](../snapshot-fault-model-v1.md) and [operational model](../operational-model-v1.md)

## State and modes

`Q = {Preparing, Enumerating, Injecting, Recovering, Complete, Failed}`
with `Q0 = {Preparing}`. The process owns a private scratch directory,
baseline snapshot pairs, native observer, counters and case cursor. A case
specifies the scenario, recorded event ordinal, injection action and prefix
length. The existing per-case native transitions remain authoritative.

The standalone fault executable with no argument runs the complete campaign
and supplemental witnesses. CTest registers two campaign processes, with
fixed zero-based indices, and a supplemental test. The two processes rebuild
their own seed files and reference traces. They enumerate concrete injection
cases in the established scenario, event, prefix and action order. With `n`
as the zero-based case cursor, a process executes a case only when
`n % 2` equals its index. The cursor advances for every enumerated case. Both
shards are fixtures for the supplemental `fault` test, including when a CTest
filter selects that test by its exact name. The generation-preflight witness
runs in standalone mode and in the first shard.

## Guarded transitions

| State and guard | Transition and outcome |
| --- | --- |
| `Preparing`, supported invocation | Acquire an exclusive [native test scratch directory](native-test-scratch.md). Build the baseline seed and record the successful trace. Enter `Enumerating`. |
| `Preparing`, invalid invocation, scratch or baseline failure | Report failure and return nonzero. No scheduled case is counted as exercised. |
| `Enumerating`, next case belongs to another shard | Advance the case cursor without copying, opening or mutating a case file. |
| `Enumerating`, next case is assigned here | Copy the immutable seed to the process's own case path. Invoke the existing ordered native fault action, using a fresh child where the case requests process termination. Enter `Injecting`. |
| `Injecting`, requested fault observed | Retain the checked outcome or exact child exit witness. Enter `Recovering`. |
| `Recovering` | Reopen and check the same old-or-new generation, bytes, optional SQL rows and clean retirement oracle. Return to `Enumerating` on success or fail. |
| `Enumerating`, all cases enumerated | Require the reported returned and stopped total to match the assigned cardinality. Report per-process counters and `Complete`. CTest admits the supplemental test only after both fixture processes succeed. |
| Any failed action, process, oracle or CTest deadline | Return a failing test outcome. Later cases in that invocation carry no completed-case claim. |

## Invariants and refinement

- Even and odd case indices are disjoint and cover the serial enumeration.
  Assignment is independent of scheduler and process interleaving. The
  standalone mode includes every case and remains a reference for aggregate
  counting. Given the same native baseline trace shapes, summing shard
  counters equals the serial returned, stopped and sampled-prefix totals.
- At most two CTest campaign owners have independent file pairs, local
  counters and observer state. Each owner has at most one intentional-cut
  child active, reuses its case path between checks, and retains the existing
  small fixture bounds. A child receives only its owning process's path.
- Each run completes normally through its existing scratch cleanup. An
  intentionally interrupted child relinquishes its file handles and leaves
  its parent responsible for the recovery oracle and cleanup. External test
  runner termination can leave an abandoned task scratch directory.
- The existing CTest job bound controls concurrency. A one-job invocation
  executes the same shard set serially. The campaign entries retain the
  fault and storage labels and the mandatory native formatting fixture.
  The dedicated parallel snapshot preparation witness remains available to
  ThreadSanitizer. Coverage routes all invocations of the fault binary to
  its existing per-PID raw-profile location.

Verify the no-argument reference and both shards against the same source.
Compare their aggregate counters, run the exact `fault` CTest selection,
and record matched serial and two-job native timings. The decomposition adds
independent test execution while preserving the original per-case I/O and
power-loss qualification boundaries.
