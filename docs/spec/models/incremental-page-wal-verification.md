# Incremental page WAL verification contract

- Status: prior test contract implemented; bounded committed-source campaign passed
- Requirements: GFS-STORAGE-001, GFS-MACOS-001, GFS-CPP-POLICY-001
- Decisions: [ADR 0008](../../adr/0008-incremental-page-wal.md),
  [ADR 0017](../../adr/0017-v2-main-sync-coalescing.md)
- Composition: [incremental WAL model](incremental-page-wal.md),
  [container v2](../storage-v2.md),
  [logical fault boundary](../snapshot-fault-model-v1.md)

This is a bounded verification model for `tests/fault_tests.cpp`, using
`M=(Q,D,Sigma,->,Q0,Inv,Out)` from the operational-model contract. It does not add
a persistence mechanism or establish a refinement proof, physical power-loss
qualification, exhaustive syscall matrix or performance result.

## Fixture states and transitions

`Q={Absent,Seeded,Recording,Armed,StoppedOrReturned,Reopening,Verified,Removed}`;
`Q0={Absent}`. `D` contains uniquely owned fixture paths, exact base/target
payloads and generations, optional complete SQL results, a fixed 128-event trace,
one selected fault action, bounded write-prefix choices and request-byte counters.
Modes are `commit_cut`, `recovery_cut`, `raw_write_budget` and `sql_write_budget`.
The fixture owner and observer remain thread-confined. No other process accesses
the pair except its explicitly spawned interruption child.

| Transition | Guard, effect and outcome |
| --- | --- |
| Absent -> Seeded | Create a bounded v2 main/WAL pair with observation detached; retain exact old/new or SQL data needed by the oracle. Setup is excluded from write-budget observations. |
| Seeded -> Recording -> Seeded | Commit or recover a disposable copy without injection to discover its actual logical trace. Fail if the 128-event buffer overflows. No hard-coded total event count substitutes for the recorded trace. |
| Seeded -> Armed -> StoppedOrReturned | Restore a fresh copy; select one existing before/after ordinal or sampled write prefix; require the action to fire. Returned commit errors after arming must be `indeterminate` and poison the live handle; recovery errors return no usable handle. Process cuts require the designated child exit code. |
| StoppedOrReturned -> Reopening -> Verified | With injection detached, compare every payload byte and generation against the admitted old/target relation; reopen again for idempotence and verify WAL retirement. SQL cases compare the complete expected row values as well. |
| Seeded -> Recording -> Verified, budget modes | Record only the successfully completed candidate commit, then close owners, check request bytes/file extents and reopen for exact raw bytes or complete SQL values. No elapsed-time threshold is asserted. |
| Verified -> Removed | Remove both owned budget files before starting another budget case. The enclosing scratch owner removes small fault fixtures and handles exceptional cleanup. |

## Fault and recovery obligations

The commit campaign continues to enumerate every recorded before/after boundary
with returned I/O/no-space errors and abrupt process exit, plus deduplicated
prefixes `0`, `1`, `requested/2`, `requested-1` for nonempty writes. Root writes
also use offsets 17 and 45 to cut changed metadata/checksum bytes. These are
sampled prefixes, not enumeration of torn sectors or every byte count.

The v2 footer preparation cut is the WAL write requesting 32 bytes at an offset
at least 128 (`128+frame_count*16400`); it is not the former payload-length
formula. Recovery starting images are:

1. Complete successor WAL before the first main-file write: recovery must yield
   the exact target.
2. Complete same-generation WAL before retirement, with both target roots:
   idempotent recovery must yield the exact target.
3. Incomplete WAL stopped before its footer: main remains the exact old snapshot.
4. Same-generation committed WAL with a deliberately changed main byte covered
   by a frame: target reconstruction/replay must repair the byte before payload
   validation can accept the file. Every recovery cut still ends at the exact
   target after a subsequent clean reopen.

The deliberate main corruption occurs only with all owners closed and injection
detached, in a prepared disposable test image. It is a specific replay-before-
payload-validation regression, not an admitted external mutation of a live
database or a universal arbitrary-corruption salvage claim.

## Coalesced main synchronization [I]

For the publication order in [ADR 0017](../../adr/0017-v2-main-sync-coalescing.md),
the successful trace must observe WAL sync, changed data and first root requests,
the shared main sync, peer root request and main sync, then WAL truncate and sync.
Retain the existing exact request-byte and old/target recovery checks. Re-record
logical trace ordinals for fault enumeration instead of carrying forward old
sync event counts. A complete recovery trace starts with its own WAL sync
after validation and before main writes. A pre-effect failure of that sync
returns no owner and leaves main bytes in their previous state.

Use a disposable byte-level fixture with one valid target root, one base root,
stale or partial changed data and a complete WAL. Require exact target replay
and an idempotent second reopen. Use a separate degraded-root fixture with one
matching base root, a non-matching peer, and target parity that would otherwise
overwrite the base anchor. An injected first-root short write must target the
peer, preserve the selected root, and recover the exact target. An interrupted
recovery from a prepared single matching root carries the same obligation.

The synthesized image exercises visibility of the first root before its data;
native process cuts alone retain the operating system's page cache. Counts
identify requested syncs and cannot qualify physical device persistence.

## Request-byte witnesses

Let `B=16384`, `A=32768`, WAL header `H=128`, frame `F=16400`, footer `C=32`.
Accumulate only logical `write` **before** events of a successful observed
operation, so after events do not double count. Main offsets below `A` identify
the two root writes; offsets at least `A` identify data-page writes. Counters
measure requested bytes at the common VFS boundary, not physical device writes,
sectors, cache traffic, write amplification or latency.

- **IPWV-RAW [I]:** for each exact logical payload size 64 KiB, 1 MiB and 4 MiB,
  seed the pair, change one byte without changing length, and commit its successor.
  Observe exactly one data-page request (`B`), two root requests (`2B`) and
  `H+F+C=16560` WAL bytes. Main extent must remain unchanged and WAL must retire.
  Two clean reopens must return the exact successor generation and every target
  payload byte.
- **IPWV-SQL [I]:** seed 128 rows containing exactly 4 MiB of text using one
  parameterized multirow INSERT. Update only row zero's fixed-width integer
  `tick`. The catalog generation and that field may affect at most two data
  pages. Observe one or two data-page requests, two root requests and exactly
  `H+nF+C` WAL bytes for the observed `n` data pages, at most 32960 WAL bytes.
  Main extent is unchanged; the raw generation advances once and complete SQL
  verification checks every row ID, text byte and tick after reopening.

The budget pair retained after setup is below 5 MiB and is deleted before the
next case. A single 4 MiB seed commit temporarily needs both its main pages and
full initial redo images; setup's transient pair bound is below 9 MiB, not 5 MiB.
Small interruption fixtures retain their separate existing 2 MiB per-main bound.
No budget case routes its 4 MiB snapshot through that smaller fixture assertion.

The implementation still serializes, compares and checksums complete catalogs;
fixed-width request-byte witnesses do not establish constant CPU cost or bounded
dirty pages for variable-width modifications. The native macOS sync primitive
and its device/driver qualification are governed by the separate platform model.

## Accepted bounded observations

**[I]** marks implemented tests and the observations below, not universal
invariant proofs. The [retained evidence](../../../engineering/evidence/page-wal-v2-local-2026-11-29/README.md)
identifies source commit `54b5bbdc78adc8ba04bdbf7135ca17991240a1f7`. Acceptance ran
against those committed inputs in a frozen worktree; it does not describe the
current mutable working tree or automatically accept later changes.

The fault campaign passed 702 injected commit/recovery cases: 392 returned-error
cases and 310 abrupt-process-exit cases. The 328 sampled-prefix cases are a
subset of those 702, not an additional campaign. The four recovery images above
passed, including same-generation replay repairing the changed framed main byte.

| Successful update witness | Main data requests | Main root requests | WAL requests | Main extent growth |
| --- | ---: | ---: | ---: | ---: |
| Raw 64 KiB, one changed byte | 16384 B | 32768 B | 16560 B | 0 B |
| Raw 1 MiB, one changed byte | 16384 B | 32768 B | 16560 B | 0 B |
| Raw 4 MiB, one changed byte | 16384 B | 32768 B | 16560 B | 0 B |
| SQL 128 rows / 4 MiB text, one changed integer | 32768 B | 32768 B | 32960 B | 0 B |

These are successful observed logical VFS request-byte totals for the stated
fixtures. They include root/WAL metadata, exclude setup and do not measure device
writes or elapsed time. The complete accepted verification also passed 26
ASan/UBSan tests plus the installed consumer, five TSan checks, 16 scoped
static-analysis checks and 19 coverage checks. The retained reports define each
campaign's scope; counts alone do not establish full branch/path coverage,
independent verification, tool qualification or physical durability.
