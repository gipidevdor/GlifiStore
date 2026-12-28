# Public SQL publication through V3

- Status [I] implemented and locally verified on macOS arm64.
- Requirement GFS-STORAGE-001.
- Evidence [native public SQL cutover](../../../engineering/evidence/native-v3-sql-cutover-local-2026-12-11/README.md).
- Decisions [ADR 0048](../../adr/0048-v3-sql-cutover.md) and
  [ADR 0055](../../adr/0055-durable-paged-sql-snapshots.md).

## Authority and states

The public file API holds one checked V3 owner. Each admitted committed
generation publishes a retained root for SQL reads. Durable transactions
prepare changed tables in private pages under the retained generation.
The two page owners use the ordinary binder and typed comparisons. The
writer mutex serializes durable publishers and file maintenance. Readers
use their retained epochs and shared file gate for positional reads.
[Snapshots](v3-durable-sql-snapshots.md) · [Private writes](v3-private-paged-sql.md)

| State and guard | Action | Result |
| --- | --- | --- |
| Opening an existing path | Admit the V3 owner and resolve its checked WAL mode. Check catalog metadata and retain the root epoch. Earlier envelopes reject before WAL admission. | A retained root or a checked rejection without a SQL handle. Recovery can precede a later metadata or resource rejection. |
| Admitted paged reader | Retain the checked epoch and read the reached table pages under the file owner. An explicit transaction records its table dependency. | One complete result or the first reached failure. |
| Prepare a write | Check the retained catalog's logical dimensions. Bind and evaluate the statement against private pages or the retained root. Prepare successor rows and their exact key proof before changing the private view. | Successful private statement or first statement error. |
| Private, commit | Under the writer mutex, validate dependencies and admit any supported rebase. Prepare the checked successor and publication token before arming its transport. | A dependency conflict closes the transaction. Other definite preparation failures leave the explicit context active. |
| Armed, V3 commit | Complete the selected transport below. Reacquire any lent file gate before adoption or quarantine. | On success publish the prepared SQL generation before returning. An armed failure poisons the owner, closes the participating contexts and requires recovery. |
| Consolidate | Prepare placement from checked private groups. Admit supported physical BIGINT blocks and update their directory through the same file commit. | One unambiguous layout for subsequent recovery. Pinned readers keep their earlier view. |

## Outcome and recovery trace [I]

This table refines GFS-STORAGE-001 at `Transaction::commit`,
`commit_with_metrics` and implicit publication. The guards are in
`src/core/database.cpp` (single and [group](v3-bounded-group-commit.md)
publication) and `src/storage/paged/file.cpp` (commit, checkpoint and open).
Let B be the immediately preceding adopted root, T the admitted
successor and H the last synchronized home boundary. H may lag B. A
successful publisher adopts T under the writer and exclusive file gate.
The SQL publication exchange selects T for subsequent pins. Prior readers
keep their own epoch. A process can stop after durable selection but before
SQL visibility or return. A receipt is volatile and conveys no replay right.

| Transition or guard | Authority and visible result before interruption | Admitted pair on ordinary reopen |
| --- | --- | --- |
| Admission, planning, empty-log binding or predecessor settlement | B remains published. A refusal before successor arm leaves T unpublished. A partial checkpoint can leave retirement pending. | Require the surviving checked predecessor authority. Complete its outstanding installation as required. |
| [Ordinary redo](v3-file-foundation.md), mode 0 | Sync the complete record, install after-images and sync each required anchor. Immediate retirement also truncates and syncs WAL before adoption. | A complete admitted record replays T even if the caller lost the reply. A recognized incomplete record needs the checked stable main. Invalid authority rejects. |
| [Retained redo](v3-retained-redo-prefix.md), mode 1 | Each synchronized record has its own synchronized home installation before acknowledgement. Keep the bounded aligned prefix. | Check consecutive records and any admitted incomplete suffix. The newest complete record directs installation and repair. |
| [Sealed intent](v3-tail-intent.md), mode 2 | Sync prepared metadata, fresh tail, separate seal and parity anchor in order. Only the complete seal authorizes T while that intent remains. | A checked unsealed preparation restores the exact admitted base extent. A complete seal requires the exact validated tail and successor boundary. |
| [Metadata COW](v3-cow-intent.md), mode 3 | Sync the prepared marker before extending main. Fresh data and the target anchor share the main barrier. | With the exact marker and preserved base, a complete checked tail and boundary select T. Permitted provisional damage selects B with guarded peer repair and truncation. I/O failure or contradictory authority rejects. |
| [Deferred home](v3-deferred-home-checkpoint.md), mode 4 | Sync complete redo and transfer fresh home pages before adoption. Anchors may still name H. | Validate every admitted prefix boundary against its overlay, replay all complete records in order and repair the latest complete target before clearing redo. |
| [Installed retirement](v3-installed-redo-retirement.md) | The explicit policy can leave one installed mode 0, 2 or 3 record after the required main barriers. Block the next arm until retirement succeeds. | Resolve the surviving record by its original mode or require the strict clean pair after retirement. |
| Checkpoint, prefix pressure or incompatible successor | Settle any deferred home boundary before retiring its log. Retry a failed retirement under healthy authority. No successor can arm over the debt. | Keep every previously acknowledged change. A checkpoint alone has no new SQL publication. |

Classification requires the full [wire guards](../storage-v3.md) for identity,
quota, checksum, record extent, anchor pair and root transition. The empty
or admitted incomplete WAL guard requires the exact selected main extent.
An incomplete suffix after an admitted record uses that profile's prefix
rules. No heuristic scanning for a later footer is allowed. A complete
record can survive before client acknowledgement. Success of `open`
checks metadata and can leave descendant errors for later access.

## Failure scope and reconciliation [I]

| Observation | State and first observable outcome | Required action or oracle |
| --- | --- | --- |
| Admission exhausted or private statement rejected | A reached `busy`, `limit` or statement failure precedes this operation's publication. Earlier private edits remain private. | Release capacity or correct the statement. Explicit rollback drops only private state. |
| Dependency conflict on final commit | `conflict` closes the rejected transaction. A declined group may first take the individual path. | Re-evaluate dependencies in a new transaction. A backup path conflict concerns the destination name. |
| Failed predecessor sync or checked staging read before arm | Definite rejection of this successor with the reached error. Earlier acknowledged work can already have moved home. | Honor pending checkpoint debt before another arm. The active explicit transaction can roll back or attempt preparation again. |
| Terminal write failure, no space, failed read or sync, handled allocation failure during armed transport | `indeterminate` closes this submitting writer and every member of its armed union. Poison the file and SQL authority. No private successor is exposed by this call. | Retire all dependent handles and reopen the same pair. A request observing earlier poison fails its health check and keeps its unsubmitted private context until released. |
| Process loss, missing acknowledgement or lost reply | The caller has no reliable return value. The fault can occur on either side of adoption. | Reconcile against the checked recovered operation record. Group fallback can have distinct outcomes for each independent publication. |
| Open rejection before repair arm or failure during armed repair | Return the reached diagnostic before arm. A failed armed repair transfer or barrier yields `indeterminate`. Neither failure exposes a SQL owner. | Preserve the pair. Resolve the cause and reopen with the remaining authority. Stop on contradictory evidence. |
| [Backup](v3-verified-backup.md) interrupted before or after installation | A failed source checkpoint retains its own retry rules. Before the exclusive link the operation has installed no main. An error after a successful link can report `indeterminate` for the target while the source stays healthy. | Isolate destination and staging names. Verify a complete pair on a separate working copy. A source already reporting poison requires its own reopen. |

Short positive native transfers advance the exact remaining span. The error
boundary is a failed checked operation. A reached failure can follow a
partial prefix, including a failed full synchronization after a complete
footer. The first reached error before successor arm remains definite for
that successor even if predecessor settlement changed physical bytes.

Write a unique operation key and immutable payload evidence in the same SQL
transaction as the edits. Preserve the two files, close retained handles and
use the [restore and reconciliation procedure](../client-semantics-v1.md#restore-drill-and-reconciliation).
After successful recovery and integrity verification, a matching record
settles the database effect. Retry the whole operation on verified absence
using that key. Stop on inconsistent payload or failed verification. This
procedure depends on marker retention and excludes external effects.

## Verification obligations and limits [P]

Compare exact predecessor and target rows, application markers, anchors,
extent and WAL across cuts before and after each reached transfer and
barrier. Exercise short prefixes, failed synchronization, disk exhaustion,
allocation rejection, residual WAL, a second interruption during repair
and an ordinary second reopen. Require full membership or absence for an
armed group. Check the first error, transaction liveness and later health
separately. Verify target-only installation uncertainty with a usable
source. Relevant source witnesses include `tests/paged_storage_tests.cpp`,
`tests/concurrent_writer_fault_tests.cpp` and `tests/v3_public_database_tests.cpp`.
The original cutover evidence above covers its recorded revision only.
Injected I/O, allocation faults and stopped children have different failure
boundaries. Power loss, real device exhaustion and native barrier durability
remain qualification obligations.

For F admitted frames, page size P and W stored WAL bytes, live transport
and ordered verification cost O(F·P + W) byte work plus admitted base checks,
planning, predecessor debt and native barriers. Reopen checks log and main
boundaries and can revisit each complete frame. A deferred prefix holds at
most eight records within the one MiB logical and physical bounds. Replays
use bounded transfer windows. A failed attempt can add the reached prefix
again on each manual reopen. No elapsed-time bound follows from bounded
byte counts. Full catalog audit and complete backup have their own
[graph](v3-current-content-verification.md) and [extent](v3-verified-backup.md)
bounds.

## Ordered row identities

A file table's run mapping relates each SQL encounter ordinal to an immutable
positive RowId in increasing order. Dense identities occupy only the inline
first coordinate. A gap starts a new run, addressed by its first ordinal.
Appending assigns exactly consecutive IDs after the retained high water.
Deleting a row preserves every surviving identity and the high water. Column
placement alone has no effect on row identity. In-memory-only tables do not
allocate or update this mapping.

Bounds use the admitted table row count and 64-bit high water. A paged
reader uses the stable identities in checked directory locators. Private
row frames preserve each live identity through preparation. A rejected
operation cannot publish a partially updated directory.
Append with a contiguous last run and no detach takes constant time.
A new run costs amortized constant time under a private owner and copies only
the existing run records if shared. Single erasure and detachment take time
and space linear in the number of runs, with no row or cell reads.
A direct ordinal lookup uses a logarithmic search in the run boundaries.
The complete file publication and replay bounds are governed by the V3 file
and the native table-plan contracts.

Verify a fresh V3-only public file, exact typed results and constraint
outcomes after reopen, deferred descendant failure, private views of older
epochs, disjoint and conflicting commits, stable surviving RowIds,
consolidation/reopen and armed faults through the replacement owner.
