# Native comprehensive reference campaign

This development-only campaign extends the [native scale model](native-reference-scale.md)
with independent serial workloads, concurrent clients, process-exit recovery and
process-attributed resource counters. It compares three durable profiles on the
same host: delta, explicitly consolidated and independent reference. The scope is
the common admitted SQL subset; official standardized OLTP/OLAP scores require
their full transaction, schema, compliance and audit rules.

## States and outcomes

| State and guard | Transition and outcome |
| --- | --- |
| Admit | Require an Apple-native Release build, exact executable identities, a new output directory and existing disposable scratch parent. Bound rows, participants, operation counts, timeout and disk extent before launching. |
| Prepare | Allocate a fresh private trial directory. Rotate the profile order for each repeated observation. Each child owns its database and processes; the driver owns its temporary directory. |
| Execute | Launch an explicit argument vector in one process at a time. Capture complete stdout, stderr, status, native settings, and elapsed time. The workload validates its fixture, successful observations and expected rejection outcomes. |
| Validate | Require one JSON record, admitted workload and shape, exact engine identity, finite positive durations, bounded complete samples, success and stated oracle. Compare independent result coordinates where present. Classify timeout, resource rejection or incorrect result as a failed trial, with its diagnostic. |
| Clean | Reap the child before deleting only its allocated temporary directory. Preserve the observed file allocation and all accepted raw records. A failed trial cannot contribute a successful timing. |
| Summarize | Compute per-trial metrics, independent profile medians, within-process nearest-rank distributions and observed ranges. Derive throughput from completed operations and the same measured wall boundary; omit undefined or unobserved values. |
| Publish | Retain accepted raw observations, exact source and binary identities, commands, environment, findings and checksums. Apply the two-campaign retention registry only after validation; link superseded observations to their immutable history. |

The campaign's scope, fixture SQL, resource counters, worker and durability
settings are data associated with every observation. An unavailable native metric
is represented as unavailable; zero is a measured counter value only when its
source supports that distinction. Process-attributed disk bytes and block
operations are distinct from device traffic and device IOPS. Process CPU time can
exceed wall time with parallel participants. Process energy, when exposed, is an
OS attribution rather than a whole-device energy measurement. Percentiles use
explicitly identified sample populations; insufficient populations have no
qualified tail estimate. A reopen or abrupt process exit does not flush operating
system caches or establish a power-loss recovery guarantee.

## Bounds and verification obligations

For `T` trials, `S` operation samples, `N` input rows, `C` columns and `K`
emitted cells, the driver has O(T + S) retained record coordinates and O(S log S)
summary ordering cost. Child execution and storage costs follow the workload's
model, including preparation, failed admission, result materialization and cleanup.
Only one fresh fixture is retained during a child observation. For large working
sets, distinct partition owners and their admitted byte budget are explicit;
client dispatch and full logical bytes read are reported separately from device
bytes. Admission must account for available disk headroom and the host memory
size, and the large profile may report an unsupported or unexecuted population.
No privileged cache flushing, system-wide workload changes or kernel settings are
required. Timeout and abnormal completion preserve the diagnostic and bounded
cleanup; a child failure never establishes a performance result.

The independent fixtures use exact typed value, row, order, transaction and
result oracles. Validate all declared samples and successful/failed operation
counts before summarizing. Source identity covers the executed native code and
the driver; compile mode and linked reference provenance remain part of the
environment. Compare successful arms only within the same profile and measure
preparation, durable checkpoint, consolidation and client dispatch boundaries
separately. The native adapters explicitly request checkpoint where the
ordinary profile previously installed and retired all redo as part of commit.
The native scale commit interval retains that complete boundary. The reference
keeps its separate measured checkpoint phase. Each individually durable
workload includes checkpoint in its existing commit interval. For mixed concurrent service, the report derives checkpoint-inclusive
throughput from the measured client wall and final checkpoint intervals. The
raw client wall interval and its process resource metrics cover client service,
and acknowledgement latency and final checkpoint latency are reported
separately. Fixture preparation and explicit consolidation settle
their corresponding home boundaries before the measured query phases.

Each concurrent native arm declares its checkpoint contract in its attested
benchmark source and emits the same version in each observation. The preceding
immediate-retirement contract retains its zero native checkpoint interval and
empty process-loss WAL. The explicit-checkpoint contract records a positive
final checkpoint interval for live read and mixed profiles. Its recovery
fixture stops after one acknowledged admitted write and a private uncommitted
change. The native WAL retains that bounded aligned redo record, at most one
MiB. Reopening verifies the exact committed relation and retires the record
within the reopen interval. The external reference keeps its existing
recovery and checkpoint boundaries. The live and independent offline
validators derive the expected version from the measured arm metadata; an
earlier immediate-retirement arm cannot select the explicit policy through
its result. Historical standalone comparison retains its original immediate
native transport by disabling automatic small deferred commits.

Tests cover malformed admission, complete JSON, representative small
profiles and exact results; native Release campaigns retain raw evidence. The
formal protected-performance gate, structural coverage, physical durability and
official benchmark certification remain separate obligations.

The [offline validator](../../../engineering/validate_reference_campaign.py)
admits a completed output directory and checks measured source bytes, exact
trial coordinates, rotation and recorded argument vectors, the independent
integer and serial fixture oracles, role-specific concurrent attempt counts,
recovery boundaries and large logical byte totals. It requires diagnostic
records for rejected trials and excludes incomplete matched populations from
summaries. It recomputes the statistics, including sample counts, nearest-rank
percentiles, medians, ranges and derived throughput; optional binary verification
requires the original measured Release executables. The validator checks the
retained observation against its contract. It cannot reopen the cleaned fixture
or independently establish the authenticity of the underlying operating system
counter. The live trial performs those physical-file and native API checks.

## Partitioned large-value working set

The large-value probe accepts an explicitly sized, fresh durable dataset in
one or more independent partitions. Every partition contains the same schema,
consecutive global primary keys and independently regenerable non-NULL ASCII
TEXT values. Each fixed payload is 128 KiB. At most 256 records (32 MiB logical
payload) occupy one partition. The total logical payload is a positive multiple
of 32 MiB, capped at 32 GiB. Allocation admission checks a conservative eightfold
extent allowance before starting; a failed check creates no database.

| State | Guard and transition |
| --- | --- |
| Admitted | Target fresh private directory and bounded requested payload. Create the directory exclusively. |
| Loading | One partition owner at a time, fixed bind batch, a single transaction per partition, followed by the durable checkpoint and optional explicit consolidation. Count committed rows and phase durations. |
| Ready | All partitions exist, logical bytes are exactly the requested amount; close each owner before scanning. |
| Scanning | Open each partition, perform a complete ordered read, close owner; verify every key and every TEXT byte against the deterministic oracle and sum logical payload. Record open, complete materialization and verification times separately. |
| Accepted | The fixture and full scan have identical cardinality and logical byte totals. A complete raw record includes process-attributed metrics, file allocation and timings. Any failed Result aborts the trial and leaves cleanup to the private-directory owner. |

For `N` records, `B` payload bytes and `P` partitions, client fixture generation,
output verification and logical read are O(N+B+P) and retain O(32 MiB) output
plus one fixed bind batch and current engine owner. Client-retained data do not
grow with P except the constant-dimensional counters and path generator. The
physical extent and transfers may be larger than logical payload B due to page,
index and WAL overhead. The large population exceeds RAM only when its fully
materialized logical payload B exceeds the actual host's admitted RAM bytes.
A client-partitioned run is not evidence that a single relation has that capacity.

## Paired analytical optimization qualification

Preserve the accepted pre-change source in a separate clean checkout and build
it and the candidate with the same native Release configuration and reference
library. Each retained executable belongs to exactly one source manifest; the
reference arm uses the pre-change binary. The existing serial analytical
fixture and scale fixture remain unchanged across arms. The analytical shapes
use 1,000, 10,000 and 100,000 rows, with exact full-scan, complete nonindexed
ordering, grouped JOIN, bounded three-relation JOIN and ranking oracles. These
are the established serial sequence, not isolated first queries on reopened
owners. The stock scale retains its small and large controls and exact query
digests through one million rows by thirty columns.

Rotate the five `(prior/delta, candidate/delta, prior/consolidated,
candidate/consolidated, reference)` arms once per pair. Require every arm to
complete its live oracle and its expected sample population. Compare the
candidate and prior metrics in the same pair; a performance rejection or
unexpected SQL failure prevents publication of that profile. Retain the
prior/post medians, median and range of within-pair ratios, and reference
ratios separately for time, peak RSS and retained file extent. A failed trial
does not enter a matched statistic. Source and binary digests are rechecked
after the serial campaign. At most one private database fixture is retained
during a trial; all temporary owners and processes are settled before deleting
their private scratch directories. The fixed host gate remains a distinct
admission decision from paired observations on the actual local host.

The ranking owner control independently loads the same analytical fixture,
performs the first ranking call on the live owner before any other SELECT,
then closes and reopens the file for a separate first call and three repeats.
It checks each emitted rank and primary key against the unchanged sorting
oracle. Setup and reopen remain separate intervals. The before/after resident
counters have the process lifetime's peak semantics, while each latency has
the individual query boundary. Exact-owner reuse after the first call does
not establish a cold-device-cache measurement.

## Paired system qualification

Extend the same five-arm comparison to the complete comprehensive profile
inventory. Keep the existing fixture coordinates, workload oracles, operation
counts and durability settings. Within the admitted plan, run reader and mixed
client profiles first, followed by durable scale, serial mutation, recovery,
analytical, TEXT and partitioned large-value profiles. Preserve the existing
repetition counts. The large population retains its explicit logical extent
and conservative scratch admission. One private child and fixture are live at
a time, including in the recovery profile. Rotate the five arms per repeated
profile and keep the raw operation samples, exact output, process metrics,
command identity and source/binary manifest checks from the analytical driver.

Separate the profile coordinate (rows, width or operation count, participant
count or logical payload MiB) from its metric. An empty coordinate is absent.
Produce per-arm medians, within-pair ratio intervals and independent external
reference medians. Validate role-specific attempt counts, successful write
acknowledgments, rejected attempts, checkpoint and reopen intervals and the
exact workload results with the existing independent comprehensive oracles.
Zero counters have their original measured meaning. Reports retain latency,
throughput, CPU occupancy, residency, file extent, attributed traffic and
energy with their stated boundaries. Abort an incomplete profile rather than
publish a statistic from a partial pair. The preceding accepted analytical
campaign remains separately reproducible from its recorded revision.
