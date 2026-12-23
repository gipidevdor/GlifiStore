# V3 erasure rebase, consuming COW publication, compound paths and projected ranges

Evidence `GFS-EVID-NATIVE-V3-ERASURE-RANGE-BULK-20261223`.
The paired predecessor is the complete local checkpoint
`88e0d233f87a8a6aced32d72fda8927cdc5b089a`.
The [prior production manifest](prior-source-sha256.txt) lists 206 paths,
SHA-256 `21e5c1172b0c652d042e85d1b614a1a5b237b307006d414f65f5f49db6be5854`.
The [candidate manifest](candidate-source-sha256.txt) lists the same paths,
SHA-256 `86eb584f362e50c4515c1c225589b4af52970d489d2eab086289659bf08392ba`.
The [candidate verification manifest](candidate-verification-source-sha256.txt)
adds the complete native verification inventory (296 paths), SHA-256
`a14a2261e2c89f99cbd365d980f9204629c19577267d1f8734a726041480f4d6`.
The [source patch](candidate-source.patch.gz) applied to the checkpoint
reconstructs both inventories.

## Architectural changes

- [ADR 0100](../../../docs/adr/0100-v3-consuming-staged-publication.md) and
  [ownership model](../../../docs/spec/models/v3-consuming-staged-publication.md).
  The private publication transfers its exclusive page staging owner and
  releases the scratch storage immediately after its last checked physical
  use. Fresh-tail public SQL commits with at least 4,096 complete logical
  frames can use the existing 160-byte COW intent. Exact admission, digest,
  page ordering, full logical WAL quota and durable barriers remain enforced.
  The explicit ordinary and COW controls remain available.
- [ADR 0101](../../../docs/adr/0101-v3-pair-publication-witness.md) and
  [compound model](../../../docs/spec/models/v3-pair-publication-witness.md).
  Exact owner-bound construction and independent census witnesses establish
  the pair primary index against its actual table and directory. A single
  admitted retained-key or key-changing UPDATE and DELETE can use bounded
  path copies, preserving stable RowIds and checking duplicates. Lazy reopen
  independently verifies the predecessor before trusting the witness.
- [ADR 0102](../../../docs/adr/0102-v3-bounded-erasure-rebase.md) and
  [erasure model](../../../docs/spec/models/v3-bounded-erasure-rebase.md).
  Admitted unary BIGINT UPDATE and DELETE histories retain original hits and
  absent keys, track prior erasures when translating logical work bounds, and
  verify current row versions and exact row/cell/byte budgets. A disjoint
  structural group may share one publication on one row-backed table.
  Other histories retain the conservative checked validation route.
- [Paged ordered SELECT](../../../docs/spec/models/v3-paged-ordered-and-aggregate-select.md)
  and [JOIN pipelines](../../../docs/spec/models/v3-paged-joins.md).
  The registered epoch, descriptor and exact lane mask bind a checked dense
  range proof. Eligible ordered projections and independent JOIN sources
  use the needed typed lanes and row coordinates. Mixed placement,
  unsupported lanes and unproved input retain ordinary admission and work;
  the first cold projection validates its actual requested carriers.

## Native verification and measurements

Native Apple M4 arm64, macOS 27.3.1 (26C91), 16 GiB. Final native Release
and the separate ASan/UBSan profile pass all 131 tests and the respective
installed-package consumers. The pair publication tests retain all existing
cases in a separate concurrency-labelled CTest profile. Fault witnesses
cover ownership consumption, pre-arm rejection, checked WAL and COW transport,
recovery cuts, exact mixed structural groups and primary-key phantom rejection.
The finite COW abstraction enumerates 291 states and 740 transitions. The
separate [bounded fuzz profiles](checked-fuzz-summary.md) complete 10,000 SQL
and 769 paged-file executions without failure artifacts.

The protected performance admission is inconclusive because the pinned
macOS build is 26B131, while native observations use 26C91. Measurements
remain local paired evidence and preserve each tested preparation,
acknowledgement, checkpoint, result and residency boundary.

The [native bulk protocol witness](bulk-native-candidate-86eb584f-witness.json)
checks the complete content after reopening, exact root and marker checks,
main and WAL transfers and the synchronization order. The 100,000-row fixture
uses ordinary redo; the 400,000- and million-row fixtures use 160-byte
markers and zero WAL payload reads. Explicit ordinary mode writes 73,770,528
and 187,248,256 WAL bytes, respectively; main bytes are identical for the
same shape. The complete logical quota and checked home synchronization
remain in force.

Independent review exercised two previously uncovered placement interactions.
A proven bounded stale unary DELETE against an independently encoded and
checked metadata-only descriptor on the same registered V3 owner now declines
the structural rebase and returns the ordinary terminal conflict. In the
pre-correction native witness the plan returned `invalid_argument` because
its consolidated prefix exceeded the successor extent. The final compact
fixture verifies the old and current owners, exact rows, unchanged published
generation after rejection and reopen. A separate public mixed-key-schema
witness reproduced an incorrect retained consolidated prefix after direct
pair DELETE in the prior Release revision. The corrected path clears that
prefix, retains the original surviving RowIds and verifies all typed cells,
tombstone/index cardinality and reopen. Metadata-only pair UPDATE follows
ordinary publication and clears the previous prefix. These are separate
native correctness observations, with no accepted timing claim.

The native instrumented coverage profile passes 131/131 cases and retains
148 attributed profiles across 49 distinct executable scopes. The independent
changed-source review records 18 production paths, 328 binary/file summary
rows, 1,120 mapped changed-function records and 2,400 changed-region branch
records having a zero-count direction. The [coverage reports](coverage-reports.tar.gz)
and [review](checked-coverage-review.log) retain each owner separately. Shared
source mappings do not establish an additive global percentage or MC/DC.
All enabled LLVM 23.1.7 analysis targets, the pinned formatter and the scoped
C++23 policy pass against the final native source and verification inventories.

ThreadSanitizer passes all 51 integrated cases. The supplemental mixed
structural writer witness retains eight writers, 32 main mutations and
1,000 initial rows. The steady run completes four grouped generations with
zero conflicts. The first stale schedule completes five grouped generations
and eight independent structural generations with zero conflicts. The second
stale schedule completes four and eight respectively with zero conflicts.
All schedules verify exact cells and reopen, retain deferred WAL semantics
and emit no race diagnostics. Their instrumented timings are excluded from
the Release measurements.

## Archive of retained measurements

The full historical population is archived at [the published Git revision](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/README.md) `189874f1e7c71f7783b82c4f9c540b000d3f7851`. The fifteen registered raw and summary files are available at that revision. The local reports, probe sources and correctness evidence are preserved.

## Paired performance results

[Complete report](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/results.md) · [Reproduction commands](reproduction-measurements.sh).
The 765 accepted observations comprise the 355-observation, 25-profile
ordinary system matrix, 72 bulk, 96 mixed structural, 54 compound index,
180 projected range and JOIN, and eight alternating 1-GiB diagnostic
observations. Independent validators reproduce 3,386 statistics for the
ordinary matrix and the complete populations and statistics of the dedicated
profiles.

The 1M × 30 [bulk control](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/bulk-consumption-results.md) measures 693.712 to
555.306 ms for commit plus checkpoint (paired ratio 0.798), with attributed
writes of 547.191 to 368.617 MiB (0.674) and peak RSS of 14.031 to 14.016 MiB.
The forced ordinary control takes 654.531 ms with the original write volume.
The reference takes 144.821 ms and 9.672 MiB RSS. Complete load plus durable
publication takes 3,421.665 ms against 3,502.325 previously and 3,477.656
for the reference. The 10k default shows a paired durable ratio of 1.083,
with the same ordinary I/O volume, while the 400k large default ratio is
0.831. Explicit million-row COW measures 1.027 paired durable ratio. The
admitted large automatic policy produces the observed reduction in WAL
traffic and ordinary bulk latency. A general improvement for every arm or
short input is unproved.

The [structural writer report](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/erasure-results.md) verifies all 48 candidate
observations without conflicts, including independent membership changes.
At 100k and eight writers, the grouped COW steady workload reaches 419.83
mutations/s (3.300 paired ratio against the prior 127.22). Group-deferred
reaches 451.02 versus 235.36 for the reference (paired ratio 1.916). The
stale group-deferred case reaches 246.09 versus 192.64 (1.258 paired ratio).
Medians for the candidate eight-writer workload are four physical main
mutation generations versus 20 for the predecessor. Peak RSS is 14.92 and
15.23 MiB against 9.52 and 9.50 MiB. The single-writer profiles retain a
throughput gap and the ordinary mixed-client workload measures 88.50/85.41
write operations/s versus 249.51.

In the [compound index reopen report](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-results.md) at 100k, durable
key-changing UPDATE takes 46.819→17.151 ms (paired ratio 0.3506) and DELETE
53.353→14.450 ms (0.2730). The final extent falls from 17.0625 to 8.7500 MiB,
with a 0.25 MiB mutation tail, and attributed writes from 65.770 to 41.035
MiB. Peak RSS remains 14.375 MiB. The [canonical construction first miss](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-canonical-results.md)
falls from 5,542.083 to 142.833 µs (paired ratio 0.0262). After lazy reopen,
its first miss still takes 5.7302 ms and private UPDATE/DELETE preparation
110.253/70.204 ms. The two measured boundaries remain separate. The
canonical 100k profile records a paired load increase of 12.1%, UPDATE
preparation of 9.1% and DELETE preparation of 11.2%.

The [projected JOIN report](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/join-pipeline-results.md) measures the 100k
consolidated six-lane warm narrow JOIN from 13.622666 ms to 82.917 µs
(0.00608669 paired ratio). The two-lane variant changes from 8.483500 ms to
62.208 µs (0.00733282), and direct ordered projection from 9.030583 ms to
43.792 µs (0.00484231). Reference medians are 30.791, 29.875 and 14.667 µs.
Cold checks, broad JOIN materialization and the delta direct ordered
projection remain important costs. Broad warm JOIN is 83.701/88.809 ms
in delta/consolidated versus 30.110 ms. Peak RSS 18.469/18.688 MiB remains
below the reference 20.391, with 105.313 MiB of scratch writes in eight calls.

The ordinary million-row matrix confirms SQL load throughput of
352,933/356,266 rows/s versus 313,288. Commit and checkpoint take
519.775/511.906 ms versus 115.588. Peak RSS is 14.938/15.391 MiB versus
11.859, file extent 129.812/240.516 MiB versus 89.723. Reopen is
0.391/0.373 ms versus 1.046 and repeated point lookup 2.625/2.458 µs versus
21.583. Eight concurrent readers reach 451,657/369,211 op/s versus 370,830.
The 1-GiB consolidated single pair shows 4.749→7.235 s. Four additional
[alternating diagnostic pairs](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/large-diagnostic-results.md) yield 1.015
median paired ratio for complete load with the same effective write
volume, and the initial slowdown does not recur systematically.

Remaining high-impact work includes typed sparse compound preparation,
cold checked range acquisition and delta projections, ordinary mixed
writer and durable synchronization costs, a persistent retirement ledger,
secondary indexes, cost-based operator planning, general batch execution,
and variable-width and adaptive background consolidation. Physical media
and protected performance qualification remain open.
