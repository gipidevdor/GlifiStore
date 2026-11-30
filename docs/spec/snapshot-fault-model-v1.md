# Snapshot commit fault model v1

This is the historical whole-payload v1 container campaign contract. The common
observer remains in use; active v2 persistence and its changed traces follow the
[incremental WAL model](models/incremental-page-wal.md) and
[v2 verification contract](models/incremental-page-wal-verification.md).

This specification was defined as the prior contract for a bounded fault-injection campaign
against the existing snapshot/WAL backend. It supplements the
[storage/Foundation model](models/storage-foundation.md), the
[engine/concurrency model](models/engine-concurrency.md) and
[storage format v1](storage-v1.md). It changes no `.gsdb` bytes or commit protocol.
[ADR 0005](../adr/0005-snapshot-fault-injection.md) records the instrumentation boundary.

**[I]** identifies implemented behaviour and implemented oracle predicates, under
the stated assumptions. **[P]** identifies an unimplemented or unqualified fault
model or proof obligation. The
[retained campaign](../../engineering/evidence/snapshot-fault-local-2026-11-29/README.md)
identifies the actually executed cases. A successful bounded campaign is not a
power-loss qualification or exhaustive correctness/refinement proof.

## State, modes and assumptions

Use `M=(Q,D,Sigma,->,Q0,Inv,Out)` as defined by the
[operational-model contract](operational-model-v1.md).

- `Q={ReadyOld,Preparing,WalWriting,WalSyncing,MainAppending,MainSyncing,
  RootFirst,RootSecond,WalRetiring,ReadyNew,Poisoned,Stopped,Reopening,NoHandle}`.
- `D` contains generation `g`, complete old/new payloads `O/N`, database identity,
  main/WAL bytes, native-I/O trace, injection schedule and any observed acknowledgement.
- `Q0={ReadyOld}` with a successfully opened, previously committed generation `g`,
  valid mirrored roots, complete `O`, and an empty WAL. Seed creation/opening is
  outside the armed commit window. New files use their original generated identity.
- Modes separate `native_process_cut`, `returned_io`, `returned_no_space` and
  `prefix_then_failure`. A proposed durable/volatile filesystem model is a
  **different**, currently unqualified mode; it is not obtained by renaming a
  native process-termination test.
- One test thread owns the target handle; the commit candidate is not mutated
  concurrently. No concurrent creator, writer or external file modifier is admitted.
  Native process tests use the recorded platform and filesystem and do not emulate
  arbitrary device/cache behaviour.

`Out` distinguishes `ok`, `err(io)`, `err(indeterminate)`, failure to open,
abrupt child termination and the exact snapshot returned by a later clean open.
The synthetic no-space decision models an `ENOSPC`-like cause without setting
process `errno` or filling the filesystem; the public storage error remains its
existing `io`/`indeterminate` classification. It must not be described as a
physically full filesystem test.

## Observation boundary [I]

The private observer is compiled only into dedicated test variants of the storage
and, for integration tests, engine targets. Ordinary library targets have neither
the observer branch nor its thread-local control state. A final executable must
not mix instrumented and ordinary definitions of the inline `NativeFile` class.
The instrumented engine uses the instrumented storage; shared Grammar/Foundation
targets may be reused because they do not define that VFS implementation.

A scope installs one observer for the calling thread and restores the previous
observer on normal scope exit. Its context and borrowed path views remain alive
through every intercepted operation. The callback must not reenter the VFS,
change observer ownership concurrently, throw, or allocate unbounded trace data.
Trace exhaustion is a harness failure, not silently discarded coverage.

Observe logical `NativeFile::write`, `resize` and `sync` boundaries:

`e=(ordinal,file,operation,boundary,offset,requested_bytes,completed_bytes)`.

The observer decision and operation result supply the outcome; the event itself
does not claim a separately stored native error code.

`file` identifies the main file or WAL; `boundary` is `before`, `after` or `partial`.
An `after` event is emitted only after a full successful native operation. A failure
selected before its effect emits no `after`; a failure selected at `after` retains
the completed effect. An intentional prefix write emits one `partial` event with
its transferred count, then returns `io` or lets that callback terminate the child;
it emits no full-operation `after` event. A native error that prevents normal
completion likewise does not fabricate a successful `after` event.

Each test first records an uninjected successful trace and
then arms one selected event/action in a fresh fixture. It must check that the
target event fired; an absent event cannot count as a passing cut.

Baseline ordinals count the `before` and `after` events of successful logical
operations. Prefix selection targets a write's baseline `before` ordinal. Its
additional `partial` event is part of that one selected fault action, not a second
armed fault or a baseline event to be matched by ordinal in another case.

Directory binding adds the distinct `sync_parent` before/after operation at
the same private VFS boundary. Its path names the file whose parent is bound.
It permits only complete requests or a returned/abrupt failure, without
prefix effects. These boundaries do not automatically enumerate the internal
POSIX/Windows transfer-loop retries, `EINTR`, every short transfer or close.
Empty writes transfer no bytes: a cut there is a control-flow
termination point, not evidence of an actual zero-byte native transfer failure.

| Observer state | Event / guard | Effect and successor |
| --- | --- | --- |
| `Detached` | Install a live, thread-confined scope | `Recording` or `Armed`; no disk effect |
| `Recording` | Observe admitted boundary | Append bounded event; remain `Recording` |
| `Armed` | Boundary is not the chosen ordinal | Proceed; remain `Armed` |
| `Armed` | Chosen ordinal matches | Apply the selected action; mark `Fired` or terminate the child |
| `Fired` | Selected prefix's `partial` completion or later boundaries | Finish that one selected prefix action, including its planned process stop, or proceed without another fault; never silently inject additional faults |
| Any live scope | Normal destruction | Restore the prior observer; `Detached` |

An abrupt child exit deliberately bypasses C++ destructors and cannot rely on
the scope destructor. The parent owns fixture cleanup and performs recovery with
observation disarmed. Separate recovery-cut cases arm only after a prepared
recoverable starting state has been established.

## Fault actions [I]

| Action | Permitted effect and required observation |
| --- | --- |
| Stop before an operation | No effect from that operation; child terminates without stack unwinding |
| Stop after an operation | The operation's observed native effect occurred; child terminates before the caller's next phase |
| Fail before effect | Return a selected I/O/no-space failure; no bytes changed by that operation |
| Fail after effect | Retain the completed effect and return failure; no rollback of that effect is inferred |
| Prefix then fail/stop | For nonempty writes, apply a declared prefix `0 <= p < requested_bytes`, then return failure or terminate; do not pretend a successful full transfer |

Prefix choices must be recorded. Testing the first byte, midpoint and final byte,
for example, is a sampled prefix campaign, not enumeration of every byte or every
torn sector. Failure of synchronization may leave effects already visible or
persisted; a returned `io` cannot be interpreted as absence of an effect.

The native campaign selects prefixes `0`, `1`, `requested/2` and `requested-1`
(deduplicated and restricted below the request length). For 16 KiB root-slot
writes it additionally selects `17` and `45`, cutting inside generation metadata
and the checksum rather than sampling only the unchanged zero padding.

## Commit relation and injected transitions [I]

The current implementation is [snapshot_file.cpp](../../src/storage/snapshot_file.cpp).
From `ReadyOld`, preflight rejection precedes WAL mutation. Preparation copies
`N` and builds the record header/footer. Poison is armed **before** the first
WAL resize, not after the first successful write.

| Phase | Admitted ordered effect | Failure / recovery obligation |
| --- | --- | --- |
| `WalWriting` | Resize WAL to zero; write header, payload and commit footer | Any returned failure after poison was armed is `indeterminate -> Poisoned`, including failure before the resize effect |
| `WalSyncing` | Synchronize the complete WAL | Only a successful operation permits main publication to begin |
| `MainAppending`, `MainSyncing` | Append complete payload at an aligned new extent; extend an empty payload's extent if needed; synchronize main | Earlier committed payload bytes remain the old snapshot's data; failure remains indeterminate |
| `RootFirst`, `RootSecond` | Write and synchronize `g+1 mod 2`, then the other root slot | A partial root may be invalid while its peer and/or committed WAL retain recovery information |
| `WalRetiring` | Resize WAL to zero and synchronize it | Only afterwards adopt the owning new snapshot and clear poison |
| `ReadyNew` | Return success for generation `g+1` and exactly `N` | Successful commit control case must reopen the new snapshot |

An armed failure never authorizes an in-place retry through the poisoned handle.
At Database level, [database.cpp](../../src/core/database.cpp) prepares publication
ownership before storage commit; a returned `indeterminate` marks database health
and deactivates the committing transaction before exposing the candidate as a
committed in-memory generation. Other retained transactions have separate lifetime
states. Their release may be necessary before a new exclusive file open succeeds.

## Implemented oracle predicates and remaining invariant obligations

The harness implements the following assertions **[I]** for its admitted cases.
Establishing them for every execution and environment remains a proof obligation
**[P]**; the assertion names do not themselves imply a discharged invariant proof.

- **FAULT-01:** for an admitted single-commit process/prefix cut, a successful
  clean reopen returns exactly `(g,O)` or `(g+1,N)`, including generation and every
  payload byte; a mixture fails the case. Comparing only row counts or CRCs is insufficient.
- **FAULT-02:** a completed successful commit control must reopen `(g+1,N)`.
  A cut before the public return is not itself an observed acknowledgement.
- **FAULT-03:** an injected post-arm returned error yields `indeterminate`, and
  the live SnapshotFile rejects subsequent read/commit until close/reopen.
- **FAULT-04:** a known preflight rejection preserves the old visible state and
  does not claim that later post-arm errors are rollback outcomes.
- **FAULT-05:** after the first clean recovery, another clean reopen is idempotent
  in generation/payload; expected successful recovery retires the WAL.
- **FAULT-06:** Database integration compares complete expected query/catalog
  results and generation consistency, not just the raw storage payload oracle.
- **FAULT-07:** injection is detached before the verification reopen. Recovery
  interruption is a distinct enumerated campaign, with a subsequent clean reopen.

Supplemental negative cases give both roots a valid recomputed CRC but invalid
extents: below/misaligned data offsets, offsets beyond the file limit, maximum
64-bit offsets/lengths, excessive payload length, limit-crossing extents and
references beyond the actual file. These must return `corruption` without changing
the rejected bytes. They target decoder guards independently of checksum rejection;
they are not a substitute for general corrupted-file fuzzing.

The old/new oracle admits only the stated interruption model. Independently
malformed complete WAL records, changed identities, arbitrary persisted bit flips,
checksum collisions, missing files or unordered/torn device writes are not thereby
required to recover to old/new. The current implementation may fail closed with
`corruption`; such cases need separate negative or qualification obligations.

## Executed bounds [I] and qualification boundary [P]

The implemented native campaign uses an 8 KiB old payload and a distinct 40 KiB
new payload spanning multiple 16 KiB regions, a raw empty-payload case, and a
two-statement SQL UPDATE/INSERT committed as one transaction. Empty raw payloads
are a SnapshotFile case; a nonzero-generation Database catalog must contain its
encoded catalog payload.

| Exercised trace / cases | Observed count |
| --- | --- |
| Raw 8 KiB-to-40 KiB successful commit boundaries | 26 |
| Raw empty-payload successful commit boundaries | 28 |
| SQL UPDATE plus INSERT successful commit boundaries | 26 |
| Successor-WAL / same-generation repair / incomplete-WAL recovery boundaries | 16 / 10 / 4 |
| Injected returned-error cases | 294 |
| Abrupt process-exit cases | 214 |
| Total injected commit/recovery cases | 508 |
| Sampled-prefix cases, included in the preceding total | 208 |
| Supplemental checksum-valid malformed-root extent cases | 9 |

The full local ASan/UBSan campaign passed 23 tests. The evidence retains reached
boundaries, case counts and outcomes; production compile/symbol checks found no
fault observer in the exercised ordinary target configuration. Successful runs
establish these bounded observations, not every possible I/O schedule or byte cut.
Temporary database sizes and fixture lifetime are bounded by the harness; useful
traces/results are retained instead of redundant database/build artifacts.

Native process termination preserves the running kernel's page cache. It does
not remove power from a device or prove that `fsync` reached physical media.
A proposed volatile/durable image model would have to specify successful-sync
semantics, failed-sync alternatives, length/data persistence ordering, torn writes,
directory metadata and crash reconstruction before supplying separate evidence.
That model and physical power-loss, full-filesystem, allocation and complete native
syscall fault matrices remain open. No correctness or durability qualification is
inherited merely from a passing bounded campaign.
