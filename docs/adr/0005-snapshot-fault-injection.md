# ADR 0005: Isolated VFS fault injection for snapshot commit and recovery

- Status: accepted; isolated instrumentation and bounded local campaign exercised; durability qualification open
- Date: 2026-11-29
- Authority: maintainer review prioritizing write/sync crash cuts and commit-cost measurement
- Related requirements: GFS-FAULT-001, GFS-BENCH-COMMIT-001, GFS-STORAGE-001, GFS-TX-001, GFS-VERIFY-001, GFS-MODEL-001
- Model: [Snapshot fault model v1](../spec/snapshot-fault-model-v1.md)

## Context

The backend persists complete catalog snapshots, including a full WAL payload.
Its earlier malformed-file/reopen cases did not enumerate the commit I/O boundaries.
An `indeterminate` result correctly represents post-arm uncertainty, but that
classification alone is not evidence that each interrupted path recovers safely.

The immediate verification problem is to exercise the existing protocol with a
declared bounded failure model. Replacing it with delta WAL or an integrated pager
would change format, commit, snapshot and recovery contracts before the current
behaviour has been adequately measured.

## Decision

Introduce a private, thread-local, scoped observer around logical VFS write,
resize and synchronization boundaries in dedicated fault-instrumented storage
and engine test targets. Production targets retain no observer branch or TLS
state. Do not mix ordinary and instrumented inline VFS definitions in one final
executable; reuse only dependencies that do not define that VFS implementation.

Record a successful trace, arm one selected boundary/action per fresh fixture,
and verify that injection fired. Cover abrupt child termination, returned I/O and
no-space errors, and selected nonempty-write prefixes followed by failure or
termination. Include WAL truncation and empty-payload extent operations, not only
the visible payload writes. Recover with the observer detached; enumerate recovery
cuts separately from the commit traces.

Require exact generation/payload old-or-new results for the admitted process/prefix
cases, successful-commit persistence control, post-arm poison behaviour and clean
reopen idempotence. Database integration must also check complete SQL-visible
outcomes. Cases outside the interruption model can correctly reject corruption;
they must not be counted as passing old-or-new recovery evidence.

The hook is a verification seam, not a new public VFS API or a second persistence
authority. It changes no file format, CRC parameters, commit ordering, isolation or
public error contract. Code deduplication and codec naming changes must preserve
the same encoded bytes and are verified separately.

## Alternatives and limits

An always-enabled production callback would add a mutable control point and work
to every operation. A complete injectable volatile/durable filesystem would allow
different persistence models but requires a substantially larger state/refinement
contract. A native process cut gives a smaller useful experiment now, with the
kernel page cache and native filesystem still in operation.

Neither a returned synthetic `ENOSPC` nor process termination qualifies physical
disk-full or power-loss behaviour. The campaign does not automatically cover
every internal syscall retry, byte-prefix, device tear, allocation failure,
directory-entry failure or close error. Those remain explicitly separate
obligations. Record exact toolchain, platform, cut schedule and bounds with
evidence; keep all full-product and durability gates open.

## Commit-cost measurement

Measure the current complete-snapshot commit path at bounded increasing payloads
and disclose bytes, repetitions, durability settings and filesystem/toolchain.
Separate raw SnapshotFile payload commit from SQL/catalog cloning and encoding.
Do not extrapolate a universal latency, assign a comparative speedup, or declare
a delta-transition threshold without a reviewed workload and measured evidence.
Changing to delta persistence requires its own architecture decision and prior
operational/recovery model.

## Exercised implementation and evidence

The [retained local campaign](../../engineering/evidence/snapshot-fault-local-2026-11-29/README.md)
records a full 23-test ASan/UBSan run and 508 injected commit/recovery cases:
294 returned errors and 214 abrupt process exits. Its 208 sampled-prefix cases
are a subset of those counts, not additional cases. Successful traces contain
26 boundaries for raw 8 KiB-to-40 KiB commit, 28 for raw empty-payload commit,
26 for the SQL transaction, and 16/10/4 for the three recovery images.

Nine supplemental checksum-valid malformed-root extent cases exercise decoding
guards independently of checksum rejection. Production-target compile/symbol
checks found the private fault observer absent in the exercised configuration.
These are bounded implementation witnesses under the recorded native process
model. They do not discharge every possible prefix, hardware crash, syscall,
allocation or malformed-file case, nor a formal refinement proof.
