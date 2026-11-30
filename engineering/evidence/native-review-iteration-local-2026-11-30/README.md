# Native review iteration

Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2 and Apple Clang 21.0.0.
The paired performance observations use native Release C++23. Exact
results, bytes or error codes were checked for each comparison.
[Source hashes](SOURCE_SHA256SUMS) · [Frozen source](https://github.com/gipidevdor/GlifiStore/tree/0b6a659c9614f51eff57c95730cad2f5909dad1f)

The [follow-up](../native-review-followup-local-2026-11-30/README.md) retains additional scopes with its own
source manifest and paired observations. The original scopes below retain their source identity. The paired samples
are archived in the frozen revision linked alongside each historical result.

## Storage authority and v3 commit

Two different main files can name the same WAL inode through hard links.
The prior v2 and v3 owners both admitted the alias when the sidecar was
empty. Acquiring the WAL handle lock before inspection or writing makes
the contender return `busy`. Tests preserve both main files and the WAL
byte-for-byte and succeed after the first owner closes.
[ADR 0027](../../../docs/adr/0027-exclusive-wal-handles.md) · [Regression witness](storage-iteration-regression.log)

The v3 commit validates borrowed immutable page images before arm and
assembles each frame once while writing its exact ordered checksum. The
native benchmark checked complete after-images, anchors, reopened reads
and retirement after every sample.

| Frames | Reference median | Selected median | Median paired speedup |
| ---: | ---: | ---: | ---: |
| 128 | 21.059 ms | 19.520 ms | 1.079× |
| 1,024 | 70.995 ms | 60.488 ms | 1.174× |

[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/ac316758f50e7bb3bc3b54e9846788d423d28d26/engineering/evidence/native-review-iteration-local-2026-11-30/storage-v3-commit.csv) · [Build and reproduction](storage-v3-commit-reproduction.txt)

## SQL and public reads

`GROUP BY` charges the same per-key work and conservative TEXT prefix
cost as `ORDER BY`. The previous route accepted an over-budget grouped
case whose ungrouped control fits. The engine regression verifies the
`limit` outcome and existing grouping semantics.
[Regression witness](sql-iteration-correctness.log)

`DELETE` evaluates the predicate against borrowed logical rows, then
copies only survivors. A delta-only zero-match statement keeps its existing
record storage. A mixed zero-match statement preserves the established
conversion to a delta by using the existing bulk path. The change preserves
late-error atomicity and transaction dependency behavior.

| `DELETE` fixture, 2,048 rows with 4 KiB TEXT each | Reference median | Selected median |
| --- | ---: | ---: |
| ROW, zero matches | 679.02 µs | 175.77 µs |
| ROW, half match | 678.43 µs | 423.41 µs |
| Mixed, zero matches | 668.91 µs | 637.23 µs |
| Mixed, half match | 680.39 µs | 408.98 µs |

The comparison times statements on isolated transaction views. The probe
verifies affected rows and surviving values and rolls back outside timing.
[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/ac316758f50e7bb3bc3b54e9846788d423d28d26/engineering/evidence/native-review-iteration-local-2026-11-30/sql-delete-paired.csv) · [Build and reproduction](sql-delete-reproduction.txt)

`Database::query` pins the current catalog directly and returns an owning
result. Explicit transactions retain the dependencies required for commit.
The parameterized one-shot probe went from 1,437.74 to 1,330.89 ns, with all
eight comparisons favoring the direct route. TEXT adapters prioritize the
admitted string view for convertible inputs and enforce the 1 MiB limit
before copying or transferring an individual argument. The probe's oversized
borrowed argument fell from 24.20 µs to 70.79 ns per checked rejection.
[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/ac316758f50e7bb3bc3b54e9846788d423d28d26/engineering/evidence/native-review-iteration-local-2026-11-30/core-read-paired.csv) · [Build and reproduction](core-read-reproduction.txt)

## Prepared Metal and short BIGINT blocks

The automatic experimental Metal context serves one threshold pair over
its prepared shared bytes with a host count. GPU-only mode supplies the
comparison. Independent signed scalar counts checked dense, bitmap and
compacted rows, both tilings and changing thresholds. Each shape has 24
matched pairs across four fresh processes with rotated opening and execution
order. Opening costs are outside the timing interval.

| Grouped, 100,000 input rows and one pair | GPU warm | Automatic warm | GPU preparation and first | Automatic preparation and first |
| --- | ---: | ---: | ---: | ---: |
| Dense | 246.67 µs | 25.51 µs | 292.56 µs | 62.94 µs |
| 50% valid | 247.93 µs | 48.58 µs | 304.88 µs | 87.85 µs |
| 25% valid, compacted | 246.10 µs | 6.51 µs | 323.06 µs | 78.88 µs |

All one-pair cases favored automatic placement. The eight-pair controls
exercise the same GPU dispatch in both contexts and report variation across
the contexts. SQL dispatch remains a separate admission milestone.
[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/ac316758f50e7bb3bc3b54e9846788d423d28d26/engineering/evidence/native-review-iteration-local-2026-11-30/metal-single-pair.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/ac316758f50e7bb3bc3b54e9846788d423d28d26/engineering/evidence/native-review-iteration-local-2026-11-30/metal-summary.txt) · [Probe](metal-placement-probe.cpp) · [Instructions](metal-placement-assembly.log)

Partial selection now admits short one-byte deltas to the fixed-width
comparison path. The dense five-row median fell from 28.29 to 13.50 ns, the
nullable median from 21.56 to 15.39 ns and the mostly NULL median from 19.41
to 15.37 ns. The wider short blocks use the general path. All fixtures
check signed masks and their timed digests. At 17 rows and one-byte deltas,
nullable controls add about 0.5 ns in the measured sample.
[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/ac316758f50e7bb3bc3b54e9846788d423d28d26/engineering/evidence/native-review-iteration-local-2026-11-30/column-short-paired.csv) · [Build and reproduction](root-reproduction.txt)

## Verification

All 55 native CTest entries passed with fatal ASan/UBSan and Metal API
validation. Separate TSan passed seven entries including the formatting
fixture. The coverage profile passed the full suite and produced 34 separate
executable reports. Covered paths include the WAL contention cases, the host
and GPU count modes, and bounded SQL work. The NEON-disabled column probe
also passed under sanitizers. Clang-tidy reported zero failures in 35 owned
translation units. The formatter, installed consumer, documentation and
workflow checks passed.

Bounded libFuzzer ran 10,000 frontend, 10,000 catalog and 4,184 snapshot
executions under fatal ASan/UBSan. The snapshot harness reached its time
bound. The native VFS tests exercise logical I/O interruptions, and physical
persistence qualification remains open.
[Native tests](asan-tests.log) · [Race tests](tsan-tests.log) · [Coverage review](coverage-review.txt) · [Fault witnesses](fault-witness.log) · [Analysis](analysis.log)

[Integrated ASan/UBSan, build and documentation checks](publication-verification.log)
