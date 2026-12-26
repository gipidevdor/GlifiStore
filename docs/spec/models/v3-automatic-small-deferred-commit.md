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
