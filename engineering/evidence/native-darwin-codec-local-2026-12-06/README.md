# Adaptive catalog decoding and Darwin refinements

GFS-EVID-NATIVE-DARWIN-CODEC-20261206 compares the previously verified source
`34d1c27e942083af5a7c7341c21f395bdc09f690` with frozen source
`20673ca1015cd17e41ffd5722b7ee2bd5966afba` on Apple M4 arm64. The
[environment](environment.log), [source digests](SOURCE_SHA256SUMS) and
[binary patch](source.patch.gz) identify the exact tree
`d44e35a1eaba6600030a139490619b3d909f0323`. Reconstruct the parent from the
[previous campaign](../native-efficiency-followup-local-2026-12-06/README.md)
before applying this patch in an alternate index.

## Code and contracts

- The decoder gives a tall dense BIGINT column disjoint row ranges when its
  schema, wire extent, cell count and participant budget admit the split.
  Workers write directly into private column storage. The caller waits for
  all workers, settles the valid prefix in wire order and preserves key and
  malformed-cell diagnostic precedence. The caller writes one word per native
  page before dispatch to reduce peak residency in repeated opens. Full zero
  fill and page-spaced stores gave similar peak control in isolated trials.
  A busy executor selects the ordinary decoder. The existing per-column path
  handles wider admitted layouts.
  [Catalog codec model](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/models/catalog-codec-bounds.md)
- Each background worker owns a single borrowed-batch slot ordered by release
  and acquire edges on readiness and completion. A fixed array owns all
  background workers before startup. The executor continues to bound claims,
  reject overlap and join accepted borrowers before releasing their stack state.
  [Concurrency model](../../../docs/spec/models/engine-concurrency.md)
- The Darwin native BIGINT decoder gathers four checked values using two-register
  NEON tables. Short tails and the first unexpected tag follow the exact ordered
  reader. [Kernel probes](kernels/README.md)
- Opening a snapshot or page file reads the contiguous metadata peers through
  one checked range. Snapshot recovery consumes the locked main extent measured
  during open. A root validation checks its canonical zero tail and advances
  the prefix CRC by that zero suffix. Data geometry, root selection, failure
  diagnostics and durable publication order follow their existing contracts.
  [I/O admission model](../../../docs/spec/models/native-io-admission.md)

## Integrated verification

The [commands](verification-commands.log) record each build and test profile.
Native tests cover the first rejected tag on a range boundary, competing key
diagnostics, a busy executor, exact bytes and bounds, alternating submitting
callers, CRC advancement, snapshot faults and competing durable writers.

| Profile | Result |
| --- | --- |
| [Release](release-tests.log) | 91 passed |
| [ASan and UBSan](sanitizers-tests.log) | 91 passed |
| [TSan concurrency](races-tests.log) | 14 passed |
| [TSan competing writer fault](races-writer-tests.log) | 2 passed |
| [C++23 scoped static analysis](analyze.log) | Passed |
| [Installed package consumer](installed-consumer.log) | Passed |

Physical power-loss qualification remains open. The timing and residency
observations are bounded to the recorded schemas, native host and case order.

## Native observations

| Workload at four configured participants | Prior median | Candidate median |
| --- | ---: | ---: |
| Warm decode, one dense key column with 524,291 rows | 0.958 ms | 0.918 ms |
| First public reopen, same column | 2.092 ms | 1.876 ms |
| Warm public reopen, same column | 1.604 ms | 1.420 ms |
| Peak RSS over the repeated opens, same column | 14.438 MiB | 14.438 MiB |
| Warm decode, one dense key column with 131,075 rows | 0.255 ms | 0.187 ms |
| Warm public reopen, 32,771 rows and 30 columns | 1.371 ms | 1.368 ms |

The paired warm time ratios were 0.954 for the 524,291-row decode and 0.891
for the matching public reopen. With 131,075 rows the repeated public reopen
peak rose from 7.92 MiB to 8.08 MiB. The codec-only peak for 524,291 rows
was 13.75 MiB before and 13.88 MiB after. The controls include a single
65,537-row column below the default parallel threshold, an admitted wide
base, first use and both participant settings.
[Codec commands](codec/commands.txt) · [Historical codec observations](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-darwin-codec-local-2026-12-06/archive.md)

Native I/O traces show four to three `pread` calls and five to four `fstat`
calls for the snapshot shape. The pager drops from two `pread` calls to one.
Requested bytes sum to 98,304 for the snapshot and 32,768 for the pager in
both arms. Warm open medians were 90.75 to 87.00 µs for the snapshot and
59.29 to 57.38 µs for the pager. Degraded-peer outcomes and second-peer
EOF and EIO preserve the selected diagnostics.
[I/O commands](io/README.md) · [Trace](io/trace.csv) · [Historical I/O observations](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-darwin-codec-local-2026-12-06/archive.md)

The isolated predicate for a canonical root took 1,209 to 240 ns. The
isolated worker control measures 1.427 to 1.266 µs per dispatch for 32
indices on four participants. Both probes verify exact outcomes.
[Kernel commands](kernels/README.md) · [Worker commands](worker/README.md) ·
[Historical kernel and worker observations](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-darwin-codec-local-2026-12-06/archive.md)
