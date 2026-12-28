# V3 automatic bounded small-commit checkpoints [I]

Requirements `GFS-STORAGE-001`, `GFS-TX-001`, `GFS-FINAL-PAGED-HTAP-001`.
Decision [ADR 0103](../../adr/0103-v3-automatic-small-deferred-commit.md).
Implementation: [file dispatch and checkpoint](../../../src/storage/paged/file.cpp),
[catalog sparse publication](../../../src/catalog/paged_catalog_writer.cpp),
[native fault witnesses](../../../tests/paged_storage_tests.cpp),
[public SQL witnesses](../../../tests/v3_public_database_tests.cpp).
Composition: [deferred home checkpoints](v3-deferred-home-checkpoint.md),
[retained redo prefixes](v3-retained-redo-prefix.md),
[installed redo retirement](v3-installed-redo-retirement.md),
[automatic large COW](v3-consuming-staged-publication.md).

## Policy and authority

The public SQL owner selects the existing bounded deferred-home and
installed-redo prefix transports for eligible small writes by default. Its
`enable_small_deferred_commit` preference is independent of the existing
explicit broad deferred-checkpoint preference. The low-level file owner
keeps its existing ordinary default. This is a dispatch change, with no
new durable record, recovery transition, worker or external authority.

The explicit broad deferred-checkpoint policy still selects its original
admitted domain, including the retirement-only fallback. Otherwise, an
automatic small-prefix preference is applicable only when the caller has
selected neither explicit retained redo nor an explicit metadata-intent
transport. This preserves the established meaning of those preferences.
Automatic large COW and automatic small prefixes have disjoint guarded
frame domains. Disabling the new preference selects the original ordinary
transport for these small commits, subject to the other selected options.

The two applicable prefix strategies retain all original independent file
admission checks: complete logical frame and stored aligned extent quotas,
the existing maximum eight records and one MiB, exact successor, ordered
destinations, root and credit transitions. Deferred home requires a
strictly fresh alternating tail with the sole final RootSet, empty credits
and no allocator ledgers. The full-frame deferred limit is derived from
the lesser of the configured WAL quota and one MiB, rounded down to a
page multiple before subtracting the header and footer. At the standard
quota, at most 63 whole frames fit one deferred record. Compact retained
redo remains subject to both its original physical and logical caps. The
catalog planner uses the same admitted
frame bound to select fresh root placement only when there is sufficient
configured extent and the existing credit/ledger checks permit it. The
bounded sparse point writer can reserve an ordinary reused predecessor root
before it knows the actual row, index and name path length. At final identity
and RootSet encoding it may select a fresh root only when the exact emitted
count plus the two final images fits the deferred logical frame allowance,
two reserved fresh destinations remain, and credits and allocator ledgers
are empty. Changing that destination consumes one additional already admitted
home coordinate and keeps the same WAL frame count. A tight extent or reserved
destination allowance keeps the admitted reused root and ordinary fallback.
The file writer repeats its independent validation on the actual plan. The
installed-prefix fallback allows ordinary checked predecessor-root reuse
under the original exclusive ownership and snapshot proof. A failed
automatic prefix admission follows the existing ordinary transport,
including immediate retirement when explicit broad deferral is absent.

## Guarded transitions and outcomes

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Automatic policy active, admitted strictly fresh prefix successor | Append complete mode-4 redo, synchronize WAL, transfer all fresh home images, adopt the epoch. | One WAL full synchronization at acknowledgement. Earlier stable anchors remain until checkpoint. |
| Automatic policy active, mode 4 ineligible, installed-prefix admission succeeds | Append complete mode-1 redo, synchronize WAL and install/synchronize the required home anchor. Adopt the epoch. | A fully installed small target remains protected by its retained record. |
| Compatible next prefix fits both extent budgets and the record cap | Append at the synchronized aligned end. | Every acknowledged epoch remains under the same prefix invariants. |
| Prefix bound reached, incompatible successor or explicit checkpoint | Run the existing ordered prefix checkpoint before arming another record. | Required main barriers, then WAL retirement barrier. A failed checkpoint preserves the previously acknowledged authority and blocks the next arm until successful settlement. |
| Automatic prefix not admitted | Use the original admitted ordinary or metadata-intent transport with immediate retirement. | Unchanged first failure, recovery and large-commit policy. |
| Armed transfer fails, including after a prior successful prefix | Apply the selected original poison and recovery contract. | Indeterminate outcome, checked reopening resolves the admitted complete records. |
| Reader or close with an acknowledged prefix | Readers retain qualified immutable epochs; close releases descriptors without hidden I/O. | A nonempty sidecar is permitted after acknowledgement or close. Explicit checkpoint provides a synchronized empty sidecar. Existing recovery validates the entire prefix and latest target before mutation. |

The public owner never publishes before the synchronization of its complete
record and successful home transfer. Every mode-4 acknowledged page is
covered by synchronized redo; all reached data and anchors of a mode-1
acknowledgement have passed the original home barriers. Earlier original
base pages and retained snapshots keep exactly the respective mode's
existing ownership and reclamation constraints. Complete prefix recovery
does not consult the dispatch option. A low-level owner with the option
disabled can reopen and validate records written by the public default.

A checkpoint required before a later arm first records its pending
retirement obligation. If installing the previous target's home anchors
fails, its original deferred-base authority and complete redo prefix remain
available. Once its home barriers succeed, the deferred-base obligation
can be cleared. The retained extent/count and pending-retirement obligation
are cleared only after WAL truncation and its successful synchronization.
A failure during this sequence is definite for the unarmed later successor:
the prior acknowledged epoch and its qualified pages remain readable. A
retry must settle the pending checkpoint before writing any successor WAL
record. The same failure and retry rules apply to both automatic and
explicit callers. Publication poison is reached only in the independently
armed transfer path.

For `F` admitted frames of page size `P` and `R` retained records, each
write still performs O(FP) checked byte work and I/O in the existing
bounded workspace. The retained physical and logical extents are each at
most one MiB and `R <= 8`; no per-record memory owner is added. A single
mode-4 compatible prefix of `R` acknowledged writes followed by checkpoint
requires `R + 2` full synchronizations when `R = 1` and the original base
parity survives, or `R + 3` when mirrored checkpoint installation is required.
An immediately retired alternating ordinary sequence needs `3R` barriers.
The mode-1 prefix needs `2R + 1` barriers. A single prefix can incur all its
checkpoint cost when the caller checkpoints immediately; admission is
measured separately from complete retirement. Any incompatible successor
can pay at most one preceding prefix checkpoint before its normal transport.
The dispatch test adds constant work, and the original fallback and recovery
space, waiting, allocation and failure bounds remain authoritative. When a
formerly reusable root receives a fresh coordinate, the main high water can
grow by one additional page per such publication until ordinary reclamation.
This retained-space tradeoff is subject to the same checked main extent
allowance and introduces no additional logical WAL frames.

## Crossing from a deferred prefix to an automatic COW intent

Let B be the durable alternating generation, S its acknowledged mode-4
fresh successor, L the next fresh alternating generation exactly at the
4,096-frame automatic COW threshold, and N a one-frame fresh successor of
L. Both automatic preferences are active. On a healthy fixture with one
deferred record and matching original parity, settlement requires one
main synchronization followed by one WAL synchronization. The COW marker
then starts at zero and the ordinary marker, home and retirement barriers
follow in that order. The exact combined barrier sequence is M W W M W.

| Interruption | Required authority and next operation |
| --- | --- |
| S anchor transfer, main synchronization, prefix truncation or retirement synchronization | Reject the unarmed L with definite I/O failure. S and its home pages remain readable. Preserve the staged L source. Retain the acknowledged WAL before truncation, or the pending empty retirement obligation after truncation. Retry the same L in place or reopen S. |
| COW header, footer, marker synchronization or incomplete fresh data | An armed failure requires reopening. A short provisional extent cannot authorize L. Preserve S and discard the incomplete tail under its ordinary recovery proof. |
| Complete checked fresh tail, interrupted parity anchor or failed home barrier | An armed failure still requires reopening. The exact marker and matching tail admit roll-forward to L. |
| Synchronized L and interrupted marker retirement | Reopen L under the remaining marker or its already installed anchor. |
| Successful L followed by N | The new deferred record names L as its base. An ordinary reopen recovers N and retires its complete record. |

These are deterministic native transfer cuts with the reached bytes
visible on reopen. They exercise the composition of the existing recovery
authorities. They cannot establish which bytes survive a physical power
loss. Reuse one bounded staged tail across trials and check the exact
sidecar extent, recovered descriptor, home extent and qualified pages
without retaining a second 64 MiB image set. Per attempt the original
O(FP) validation and transfer bounds apply, with one preceding bounded
checkpoint at most and no change to the publication protocol.

## Local qualification

Native tests exercise exact mode/byte/sync traces, fresh and reused predecessors, precise
logical/stored extent and participant bounds, explicit option precedence,
larger immediate fallback, checkpoint failure and retry, old snapshots,
armed transfer interruption, process exit without checkpoint and exact
reopened values. Reuse the full native mode-4/mode-1 fault witnesses under
automatic dispatch. The 63/64-frame boundary has one WAL sync and ordinary
WAL/main/WAL sync respectively. The interrupted prior-checkpoint witness
retains the previously acknowledged root and original redo bytes on a
definite I/O failure, and the exact same reused successor then retries
and reopens. The public mixed SQL witness appends three consecutive mode-4
records for UPDATE, DELETE and INSERT, with unchanged stable main anchors
and exact live and reopened cell values. In an independent native
process-loss witness, the automatic mixed prefix retains three complete
records and 49,152 bytes, the automatic 1,000-row fresh insert retains one
record and 81,920 bytes, and the explicit retained-redo control retains
three complete mode-1 records and 49,152 bytes. Each stopped child is
killed before closing its owner; ordinary reopen verifies every cell and
retires its prefix. [Process-loss evidence](../../../engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/small-checkpoint-late-root-loss.log).

The [paired native evidence](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/small-checkpoint-results.md)
contains 144 accepted observations across eight workload profiles and six
source/option arms. The prior baseline is revision `189874f`, the candidate
uses the measured automatic default, and its forced-immediate control
disables automatic small selection. Both revisions' existing explicit
deferred profiles and the external reference are independent controls.
The final checkpoint is included in complete elapsed time. Ratios below
are medians of repetition-matched automatic default divided by prior
ordinary default, for 24 single-writer transactions:

| Rows | Initial placement | Acknowledgement sum | Commit plus checkpoint | Complete workload | Median acknowledgement | Acknowledgement P99 | Peak RSS |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 10,000 | Delta | 0.494 | 0.522 | 0.541 | 0.358 | 1.080 | 1.003 |
| 10,000 | Consolidated | 0.478 | 0.518 | 0.533 | 0.358 | 1.031 | 0.984 |
| 100,000 | Delta | 0.470 | 0.500 | 0.596 | 0.355 | 1.119 | 1.006 |
| 100,000 | Consolidated | 0.555 | 0.591 | 0.702 | 0.353 | 1.196 | 1.003 |

For 24 acknowledgement samples the nearest-rank P99 is the maximum of
that sample set. The 100,000-row consolidated profile exposes a tail
penalty (median observed maximum 48.770 ms to 58.462 ms) while reducing
median complete workload time from 421.000 ms to 301.104 ms. The 100,000-row
delta profile also records a higher acknowledgement tail (13.821 ms to
15.595 ms). The main
extent increases by approximately 0.36 MiB over 24 writes on the measured
profiles, while measured attributed writes decline slightly. A dedicated
single-update-plus-checkpoint control has paired combined ratios 1.043
and 0.995 (delta and consolidated). The 1,000-by-three bulk control has
paired complete commit/checkpoint ratio 1.057 with unchanged write
volume. The 10,000-by-30 bulk fallback has ratio 0.990, the same write
volume, and no retained WAL. The sustained gains and controls support the
automatic default over the admitted measured range, with tail and extent
tradeoffs explicitly retained. Physical-media durability qualification
remains open.

## Two fresh records to installed predecessor reuse [I]

Let D3 and D4 be acknowledged fresh successors of the durable D2 base.
D5 reuses D3's RootSet address and names D4 as predecessor. Require both D4
anchor barriers and retirement of the complete deferred chain before D5 can
arm. Before arm a torn second anchor is a definite rejection. Reopening must
recover D4 from the preserved first copy and chain. After arm a short new
record leaves mirrored D4 and its D3 page intact. A complete installed redo
record authorizes repairing the reused page even when the D3 bytes are torn.

Interrupt that repair again before its second anchor is complete. D4's root
page and the exact D5 record still determine the only replay. Ordinary
recovery must restore mirrored D5, including its D4 predecessor, then retire
the record. A clean second open must preserve every byte. Verify the complete
main and log images at these boundaries with the fixed two-record fixture.
The guards, costs and outcomes follow the existing deferred checkpoint and
installed redo rules. No mixed prefix or additional recovery mode is admitted.

## Installed prefix to fresh deferred home [I]

With one automatic owner a reused predecessor root can leave synchronized
installed redo. A fresh successor eligible for deferred home must retire the
installed prefix before writing at offset zero. Mixing publication profiles
in one chain is forbidden. Count this as a profile change. A failed truncate
or retirement sync rejects the successor before arm and preserves the readable
installed root. A same-owner retry must honor pending retirement first.

After arm, transport failure requires reopening. A short new header or torn
footer leaves only the previous installed generation authoritative. A complete
new record observed after its WAL barrier must restore the successor even
when the first fresh main page is torn. Check both cases through two ordinary
opens, exact main bytes, predecessor identity and empty WAL. On success
observe the old WAL retirement sync followed by the new WAL publication sync
with no main sync in between. The test uses a fixed two-generation fixture
and bounded native I/O cuts under the existing recovery rules.

## Optional commit accounting [I]

An opt-in native writer may report its last acknowledged physical publication.
The serialized file owner starts empty, including after recovery. One group
publishes one sample per durable root. A memory owner or disabled owner returns
an empty sample. A moved or poisoned owner keeps its ordinary health rejection.
The query serializes with the writer and never borrows a reader cache.

Freeze the actual WAL publication mode and the first exclusion of fresh
transport in policy, shape and page-role order. The selected profile itself
remains authoritative, including retained full redo when a fresh tail is
ineligible. Distinguish prefix repayment before intent validation, previous
retirement debt, profile change, capacity and byte pressure. Byte totals are
successful positional writes to the main and WAL files, including predecessor
checkpoint pages. Truncate, reads, sparse release, private staging and physical
device amplification are outside those totals. Count each successful native
sync and the steady-clock interval spent in it. The measured publication interval
starts immediately before any forced predecessor work and ends on adoption,
including reader-gate reacquisition, excluding SQL planning, queueing and later
explicit checkpoint. These are elapsed observations, independent of dispatch.

Publish counters only after successful adoption under the existing writer
authority. Rejection, failed transport and rollback never replace the last
acknowledged sample. An indeterminate owner remains unusable. Sampling changes
no barrier, format, transition or result. No allocation, callback, timer thread
or retained page is needed. Disabled owners take no timing samples. Bound the
additional owner and stack space by O(1). For W completed writes and B
successful barriers add O(W + B) counter work and O(B + 1) clock pairs.
Totals saturate before wrapping. Check all profile receipts against the
independent native I/O observer, prior-prefix settlement, failed preflight
and fresh owner reset. These observations cannot establish power-loss safety.

At entry count only the retained chain in the prior record and byte fields.
A standalone installed record awaiting retirement has a separate pending
obligation. Pending retirement takes precedence on retry even when the intent
must also force the old home checkpoint. The synchronous scoped observer
matches the exact two native file objects on the publishing thread and
restores the previous observer on every exit. There is no cross-thread borrow.

## Owned process loss inside a second small publication [I]

This witness refines the existing GFS-HAZ-001 process-loss and native transport
boundaries. It starts an independent fault-test executable, against its own
fresh pair, with the public automatic small-commit profile. A completed
resident compact predecessor and the following single-frame successor share
one bounded deferred WAL. Establish the acknowledged predecessor under the
same exclusive owner as the interrupted successor. Only after that first
positive outcome admit a stop at a selected native boundary or after an
explicitly checked SQL-independent file-owner outcome. The parent waits for
the stopped child, kills that exact owned process and reaps it. Successful
return, a stale stop, wrong status, missing hook or observer decline cannot
stand for the requested interruption.

| Guard at process interruption | Exact visible image before restart | Authority on ordinary reopen |
| --- | --- | --- |
| Partial second frame or injected no-space before writing its footer | Complete first record followed by exactly the reached bytes of the second, original anchors and first home transfer only | Install only the acknowledged predecessor. |
| Second log barrier just before or just after native synchronization | Two complete padded records, first home transfer only | The observed complete second record authorizes full replay even if acknowledgement is outstanding. |
| Partial second home image after successful WAL synchronization | Same full log, exact torn main tail | Install the exact successor, preserving the entire predecessor. |
| After second acknowledgement | Full provisional main and both log records | The second acknowledgement must survive owner loss. |

Check the exact main file and WAL before the first reopen and the expected
mirrored home image plus empty WAL after two consecutive normal opens. A
no-space decision models an injected device refusal at the native transfer
boundary. A prefix failure leaves an actual short native write. The
process-loss path exercises native process termination without orderly close.
No physical medium exhaustion, cache eviction, power loss, durability
qualification or new production failure mode follows from these examples.
For a fixed six-boundary matrix one child and one owner are active at once,
with O(main bytes + WAL bytes) bounded fixture work per boundary and a
single outstanding stopped-child obligation under the test runner deadline.

## Required predecessor settlement interval [I]

Before arming a successor, account for the one forced `retire_prefix()`
call in `retirement_ns` on an observed, acknowledged publication. Start
the steady clock immediately before that call and stop immediately after
its successful return. Include any predecessor anchor reads, validation,
encoding, home installation and barriers, WAL resize and barrier, and
prefix bookkeeping performed inside the call. The interval is nested
within `publication_ns` and can overlap the recorded main and WAL sync
times. Never add those overlapping observations to publication duration.

An intent with a deferred base must settle it before independent base
validation. Otherwise use the existing pending, incompatible, record,
profile, physical and logical guards in their original order. Successful
retirement clears the record count, both byte counts and pending debt.
The two sites can time at most one repayment per publication. The reason
identifies that transition even if clock resolution yields zero elapsed
nanoseconds. With no repayment, report zero and reason `none`.

Exclude successor validation, initial empty WAL binding, retirement of
the successor's own record, explicit checkpoints, backup settlement,
space release and reopen. A rejection during or after repayment discards
the private observation and preserves the previous receipt. A retry
charges only work in that attempt, including any still-pending barrier.
One constant-size interval and at most one extra clock pair per observed
commit suffice. Disabled collection reads no clock. The interval adds
no transfer, synchronization, allocation, retry or persistent state.
Check containment, absence, reason precedence and receipt retention
across capacity, profile transitions, intent admission and interrupted
repayment. Use ordered barrier observations independently of timing.
