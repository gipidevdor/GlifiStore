# V3 caller-selected checkpoint admission [I]

Requirements GFS-STORAGE-001 and GFS-TX-001.
Decision [ADR 0113](../../adr/0113-v3-conditional-checkpoint.md).
Owners: `Database::checkpoint_if_needed` and `Database::try_checkpoint_if_needed`
in `src/core/database.cpp` and
`File::checkpoint_records_for_writer` and `File::settle_checkpoint` in
`src/storage/paged/file.cpp`. Composition:
[automatic prefixes](v3-automatic-small-deferred-commit.md),
[installed retirement](v3-installed-redo-retirement.md) and
[reader authority](../concurrency-v1.md).

## Guards and outcomes

The synchronous caller retains its healthy handle through return. The
writer mutex serializes all changes to the record counters and checkpoint
obligations, even when the file gate admits shared positional reads. Observe
only that writer-owned state. A retained prefix contributes its number of
complete physical records. A standalone installed record awaiting retirement
contributes one. A retry of an interrupted retirement keeps the original
count even after a visible truncation until the WAL barrier succeeds. The
standalone and retained counts cannot coexist. Binding an existing empty WAL
has zero records and stays governed by the ordinary next-arm and unconditional
checkpoint rules. This count excludes private statements and queued writers.

| State and guard | Transition and outcome |
| --- | --- |
| Moved handle or observed owner poison | Return `closed` or `indeterminate` before threshold admission. No settlement. |
| Healthy owner, zero minimum | Reject with `invalid_argument` before storage work, including in memory. |
| Healthy memory owner, positive minimum | Return `false` without locking the file or checking any descriptor. |
| Healthy file, positive minimum | Acquire writer ownership and recheck health before reading debt. The blocking call waits. The try call attempts ownership once and returns `busy` on failure, even for a very high threshold. |
| Debt below minimum | Return `false` under writer serialization. Leave every obligation pending, including an empty WAL binding or incomplete retry. |
| Debt at least the minimum | Keep the writer and acquire the exclusive file gate. The blocking call advertises demand and waits. The try call makes one attempt without asking readers to yield. On failure release the writer and return `busy` without settlement. |
| Both locks held above or at threshold | Invoke mandatory settlement once. Check any deferred boundary and install and synchronize the required home anchors under both locks. An installed record already has this boundary. |
| Durable home established and retirement pending | Release the file gate once, retain writer ownership, truncate the WAL and synchronize it. Clear the counters and pending flag only after synchronization. Return `true`. |
| Reached settlement failure | Propagate the original diagnostic and retain all remaining debt. Earlier completed home installation can stand. Poison is published before gate release if authority becomes indeterminate. |

Linearize `busy` at failed acquisition, a decline at the serialized count
read and success at completion of mandatory settlement. A subsequent commit
may create fresh debt before
the caller observes the result. A larger minimum can skip an interrupted
retirement. Use one or ordinary checkpoint to request that retry. The next
commit still settles pending obligations before arm. No new SQL generation,
retirement receipt, sparse maintenance, record encoding or recovery choice
is produced. Retained readers keep their generations. An earlier crash uses
the same prefix and partial-checkpoint guards as ordinary settlement.

## Reader overlap during conditional retirement [I]

Only the two admitted conditional calls lend an owned exclusive gate to
settlement. Reject a supplied unowned gate before I/O. A failed anchor
check, write or synchronization leaves the gate held and redo intact.
After the final required home barrier, discard the deferred base and
release the gate before truncation. An already installed record or a
retry with synchronized home follows the same handoff directly. Keep
the writer mutex until return. No gate reacquisition, new reader lease,
publication or file-health transition is needed during this suffix.

Readers borrow only the published owner and positional main pages. Their
authority excludes the WAL descriptor, pending obligations and writer
counters. The writer changes none of the epochs, page bindings, accounting,
main images or health flags during the suffix. New commits, maintenance,
backup and reopen on this owner cannot race that work. Truncation failure,
barrier failure and diagnostic allocation failure all preserve the retry
count. A retry takes both locks again, even if the WAL appears empty.
Any interruption follows the same installed-home recovery guards.

Ordinary checkpoint, sparse release, backup settlement and a successor's
mandatory prefix retirement keep their existing gate across settlement.
Their callers can still need exclusive access after the WAL barrier.

## Bounds and verification

Compare positive counts directly, including the maximum representable
threshold. No addition of threshold to record count is needed. A decline
takes constant work and space after writer admission, zero file requests and
zero exclusive gate acquisitions. A hit adds this same check to settlement.
Installed redo takes a WAL truncation and synchronization. Deferred home
can also require reading two anchors and writing and synchronizing up to
two home slots. The exclusive interval ends before one truncation and
one WAL barrier, with one unlock and no additional I/O or allocation.
Writer occupancy includes these operations and reader admission has no
elapsed-time guarantee. Scratch remains a constant number of checked pages. On a
failed attempt charge the reached prefix again on each caller-directed retry.
There is no internal retry of the request, timer, cancellation or new owner.
The try form takes at most one writer attempt and one gate attempt, with
constant extra space. A failed attempt can be spurious and costs no file
requests. A later caller retries admission from the beginning. Single-attempt
admission gives no deadline for runtime synchronization or admitted native I/O.
An application requiring eventual lock admission can use the blocking form.

Review `tests/engine_tests.cpp` for zero, memory, moved handles, empty,
exact, below and maximum thresholds, both prefix profiles, one installed
record, repeated calls, pinned readers and independent reopen. Require zero
target I/O below threshold, ordinary retry after a cut at truncation or
barrier, no sparse release on either outcome, and serialization against
an overlapping publisher. Existing checkpoint cuts in
`tests/paged_storage_tests.cpp` cover the shared settlement authority.
The public transport fixture in `tests/concurrent_writer_fault_tests.cpp`
counts every observed native request under a declined threshold and rejects
any reached operation. Pause a writer with its reader gate released and
require `busy` even above the maximum debt. Pause a reader holding the shared
gate and require a decline below threshold, `busy` on a hit, and successful
settlement on retry after release. Where admission is expected to succeed,
allow at most 32 caller attempts, stopping at the first outcome other than
`busy`. Exhaustion is a test progress failure. Every forced contention probe
must return `busy` on its first call. The installed and deferred shared fault cuts in
`tests/paged_storage_tests.cpp` verify retry counts before and after the
final WAL barrier. Pause the conditional owner before WAL truncation and
synchronization. Require an ordinary reader to finish at the acknowledged
generation and a second conditional writer to report `busy`. Inject a WAL
failure after handoff and require the original error, preserved debt,
successful retry, a later decline and the same generation after reopen.

### Repeated interruption of a two-record deferred checkpoint

For both explicit and automatic deferred home, start with two acknowledged
records and cut either mirrored anchor write after a short prefix. Check
that the live owner retains both obligations and the latest logical root.
Close it. Use the same on-disk pair for every subsequent step.

| Reached operation | Required outcome and next authority |
| --- | --- |
| First reopen, no space before replaying the final record's home page | Indeterminate open. The earlier replayed bytes, torn anchor and complete WAL still permit another repair. |
| Next reopen, torn write at the same repair slot | Indeterminate open. The exact surviving anchor and both WAL records remain intact. |
| Next reopen, failure before WAL truncation | Indeterminate open. Both home slots match the target and the complete WAL remains. |
| Clean retry and a further ordinary reopen | Each observes the latest descriptor, exact home image, empty WAL and zero pending records. |

Use the native fault observer in `interrupted_deferred_home` to prove each
cut was reached. Compare bytes before every restart. The fixed-size fixture
charges each attempt separately for validation and the reached replay prefix.
The no-space decision models a refused write. Verification of every public
concurrent schedule, actual volume exhaustion and physical device interruption
remains open.
