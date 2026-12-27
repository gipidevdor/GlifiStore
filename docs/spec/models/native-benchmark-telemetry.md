# Native benchmark process telemetry

The benchmark measurement extends the [native scale model](native-reference-scale.md)
with Apple process accounting. The observation boundary is a single process
running a deterministic, checked benchmark. The benchmark defines whether its
two captures surround the complete fixture lifecycle or an operation phase
after separately measured preparation. Accounting includes database work,
verification, native library calls, workers and measurement overhead between
the captures. This is process accounting with no measurement of physical
device traffic or power loss.

## States, guards and outcomes

| State/event | Guard | Action and result |
| --- | --- | --- |
| Initial / capture | Current process; native memory, CPU and disk accounting available | Borrow no database state. Capture one owned snapshot, including process identity and cumulative counters. |
| Initial / native failure | A required API or signed-counter validation fails | Return `Result` error; emit no accepted observation. |
| Captured / workload | Bounded workload, fixture and operation oracle as described by its model | Collect samples and verify the outcome; benchmark code owns the interval and the worker acknowledgement. |
| Completed / capture | Same current process; worker scope has reached its defined terminal boundary | Capture the second owned snapshot. |
| Paired / summarize | Positive elapsed wall time, same process identity and nondecreasing cumulative counters | Check all differences, then emit one JSON object. |
| Paired / reject | Different process, nonpositive interval, regression of a present cumulative counter, checked overflow or output failure | Return an error and do not accept a benchmark record. The process entry point is responsible for exit status and the runner discards failed output. |

Capture uses `getrusage(RUSAGE_SELF)`, the existing Mach resident-size
probe, and `proc_pid_rusage(getpid(), ...)`. CPU user and system time are
converted from checked nonnegative timevals to nanoseconds. Read/write bytes
and page-ins are cumulative Darwin kernel counters. Use the V6 resource-info
flavor when admitted by the running kernel; fall back to V2 for mandatory
byte and page-in counters. Energy is emitted only from the V6
`ri_energy_nj` counter. Its nanojoule difference must be nonnegative and at
least one endpoint nonzero; an all-zero pair cannot establish energy accounting
and is emitted as `null`. A zero delta between supported nonzero endpoints is
valid. A missing energy counter on either endpoint yields null. No conversion
from CPU time, thermal estimates or arbitrary energy-impact units is used.

Native `PROC_PIDTASKINFO` may supply the process page-fault counter only when
the entire expected structure is returned and its signed value is nonnegative.
An unavailable endpoint yields null. Nonnegative regressions in paired
available counters reject the observation. The signed `getrusage` block
input/output and voluntary/involuntary context-switch counters require
nonnegative values; the context-switch total uses checked addition. Block ops
are attributable resource-accounting operations, not storage-device IOPS.
Disk byte counters can include I/O attributed outside a particular query and
exclude deferred work after capture; they do not prove physical byte traffic,
write amplification at the device, or complete cache eviction. A child process
has its own accounting; a parent-only benchmark must label that limitation.

The object retains the wall duration, CPU time deltas, CPU occupancy as
`100 * (user + system) / wall` (100% equals one busy CPU), attributable read
and write bytes and rates, block operations and their aggregate rate, page
faults/page-ins/context switches, energy difference and average watts when
available, final current RSS and process peak RSS. The peak covers the whole
process through capture and can include memory used before the first capture.
Current/peak are sizes, not differences. Watt conversion uses nanojoules per
nanosecond. Rates are finite nonnegative floating-point presentations of
checked integer deltas and positive duration. JSON null represents unavailable
measurements, including watts when energy is unavailable. A missing measurement
is never replaced with an estimate.

Single-process comparisons use the same capture boundaries for both engines.
The caller must avoid concurrent capture publication, keep all borrow scopes
valid, and serialize final output. Measurement does not modify database state,
configuration or persistence policy. Calls to Darwin resource APIs are as
provided by the OS, not atomic across APIs. Captures closely flank the caller's
monotonic wall interval, so small measurements include capture uncertainty and
the selected boundary must be specified separately for each workload. Whole
fixture counters, operation-only counters and parent recovery counters are
separate observation populations.
The telemetry API performs constant work and uses constant stack/snapshot
space, with no row-size dependence or user-controlled native extent. Output
size and the number of fields are bounded; optional data do not create an
unbounded retry. No administrative privilege, daemon launch or system-wide
counters are required.

The native bridge isolates `proc_pid_rusage`'s opaque pointer parameter and
`proc_pidinfo`'s size-based interoperability under `src/platform/`. The
objects are stack values whose size and layout match the SDK-declared flavor;
no representation is persisted. Review conversion bounds and flavor fallback,
nonnegative/monotonic accounting and the zero-only energy rule separately from
measurement success. Output structure and metrics must be validated independently
before accepting campaign evidence. Values are diagnostic observations of the
native host and require matched experiment boundaries and an independent
measurement protocol before wider performance claims.
