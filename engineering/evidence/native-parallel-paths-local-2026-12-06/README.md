# Native adaptive execution and reopen

GFS-EVID-NATIVE-PARALLEL-PATHS-20261206 compares the exact preceding
working source with the integrated candidate on Apple M4 arm64.

- Direct BIGINT reductions admit ordered signed prefixes with bounded
  task-local proofs. Direct fixed-width extrema keep the earliest equal
  representation. The caller settles exact work and replays checked
  additions when a range cannot prove its prefixes.
- A terminal packed keyed JOIN count independently probes right-side key
  runs. The caller admits the exact row and comparison debits, or replays
  the reference join to settle the first diagnostic.
- Bulk UPDATE and DELETE prepare typed comparisons in a bit mask, using
  the existing BIGINT branch, all-column NULL tests and bound scalar
  comparisons. Long TEXT work is settled before applying each row edit.
- Database open can checksum an admitted checkpoint or reconstructed redo
  image in immutable byte ranges. Packed row and dense base-column decode
  use the platform CPU codec when admitted. Ordered wire admission, key
  settlement and the existing WAL I/O sequence remain on the caller.

## Matched native observations

Source arms use the same fixtures, query text and worker options. Each
SQL reduction and write median draws on five alternating process pairs.
The join uses seven pairs. Each result has an exact checked oracle,
including pinned reads and rollback after the timed writes. Startup and
subsequent observations are separate. The write measure ends at staging,
before commit. Peak RSS includes the process's fixture setup.

| Direct aggregate | Unit | Prior | Candidate |
| --- | --- | ---: | ---: |
| small-filter warm | µs | 0.542 | 0.542 |
| small-filter first | µs | 21.875 | 23.750 |
| boundary-filter warm | µs | 45.375 | 9.667 |
| boundary-filter first | µs | 81.458 | 77.375 |
| packed-filter warm | µs | 181.708 | 28.834 |
| packed-filter first | µs | 236.709 | 118.791 |
| packed-filter-serial warm | µs | 183.750 | 198.958 |
| packed-filter-serial first | µs | 237.708 | 251.542 |
| packed-sum warm | µs | 46.917 | 29.125 |
| packed-sum first | µs | 92.041 | 123.333 |
| dense-filter warm | µs | 169.417 | 20.125 |
| dense-filter first | µs | 214.042 | 62.834 |
| mixed-sum warm | µs | 3,707.750 | 208.250 |
| mixed-sum first | µs | 3,746.667 | 245.042 |
| mixed-min warm | µs | 3,858.375 | 263.667 |
| mixed-min first | µs | 3,901.167 | 294.541 |
| packed-max warm | µs | 3,965.500 | 336.250 |
| packed-max first | µs | 4,188.791 | 421.333 |
| prefix-replay warm | µs | 181.208 | 232.209 |
| prefix-replay first | µs | 230.833 | 323.292 |

| Terminal packed join count | Unit | Prior | Candidate |
| --- | --- | ---: | ---: |
| balanced latency | ms | 36.522 | 7.019 |
| balanced peak | MiB | 7.641 | 7.703 |
| left-heavy latency | ms | 77.970 | 9.048 |
| left-heavy peak | MiB | 8.312 | 8.422 |
| skewed latency | ms | 26.109 | 6.714 |
| skewed peak | MiB | 7.094 | 7.156 |
| serial latency | ms | 35.215 | 35.139 |
| serial peak | MiB | 7.641 | 7.625 |
| small latency | ms | 0.012 | 0.012 |
| small peak | MiB | 5.812 | 5.750 |

| Staged typed mutation | Unit | Prior | Candidate |
| --- | --- | ---: | ---: |
| update-null | ms | 10.134 | 6.847 |
| update-numeric | ms | 13.813 | 6.913 |
| update-short | ms | 13.688 | 6.914 |
| update-long | ms | 17.105 | 10.441 |
| update-mixed-long | ms | 16.629 | 10.412 |
| update-threshold | ms | 3.326 | 1.720 |
| update-small | ms | 0.078 | 0.078 |
| update-serial | ms | 17.057 | 17.100 |
| update-bigint | ms | 1.563 | 1.587 |
| delete-null | ms | 8.830 | 5.853 |
| delete-numeric | ms | 12.728 | 5.703 |
| delete-short | ms | 12.724 | 5.985 |
| delete-long | ms | 15.609 | 9.286 |
| delete-mixed-long | ms | 12.787 | 7.272 |
| delete-threshold | ms | 3.062 | 1.447 |
| delete-small | ms | 0.063 | 0.064 |
| delete-serial | ms | 15.832 | 16.124 |
| delete-bigint | ms | 2.601 | 2.584 |

Codec measurements use verified canonical in-memory bytes. Public file
measurements include file open, verification and catalog decode, with a
new owner for every observation. The operating system's file cache is
uncontrolled. Both sources use one and four participants. Small and narrow
shapes are retained as controls. The
standalone storage arm measures serial file admission without decoding.

| Codec and public reopen, first observation | Unit | Prior 1 | Prior 4 | Candidate 1 | Candidate 4 |
| --- | --- | ---: | ---: | ---: | ---: |
| short codec | ms | 0.115 | 0.112 | 0.117 | 0.110 |
| short file | ms | 0.371 | 0.358 | 0.357 | 0.351 |
| narrow codec | ms | 0.492 | 0.475 | 0.496 | 0.483 |
| narrow file | ms | 1.169 | 1.135 | 1.137 | 1.153 |
| boundary codec | ms | 0.208 | 0.187 | 0.208 | 0.181 |
| boundary file | ms | 0.603 | 0.556 | 0.594 | 0.550 |
| medium codec | ms | 0.747 | 0.560 | 0.751 | 0.579 |
| medium file | ms | 1.938 | 1.685 | 2.023 | 1.490 |
| wide codec | ms | 2.814 | 2.194 | 2.487 | 2.232 |
| wide file | ms | 7.553 | 5.405 | 7.643 | 6.185 |
| large codec | ms | 8.074 | 7.318 | 7.920 | 7.303 |
| large file | ms | 19.968 | 23.030 | 19.968 | 20.755 |
| base-short codec | ms | 0.137 | 0.137 | 0.138 | 0.139 |
| base-short file | ms | 0.405 | 0.359 | 0.406 | 0.357 |
| base-wide codec | ms | 1.470 | 1.565 | 1.604 | 0.841 |
| base-wide file | ms | 3.483 | 3.333 | 3.390 | 2.083 |
| base-mixed codec | ms | 3.060 | 3.003 | 2.984 | 2.600 |
| base-mixed file | ms | 5.362 | 5.126 | 5.110 | 4.245 |

| Large public file controls | Unit | Prior 1 | Prior 4 | Candidate 1 | Codec only | CRC only | Combined |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| First | ms | 24.730 | 23.250 | 20.149 | 17.649 | 17.951 | 20.725 |
| Repeated | ms | 24.647 | 15.277 | 18.891 | 15.239 | 15.590 | 12.908 |
| Peak | MiB | 109.312 | 109.750 | 109.281 | 109.719 | 109.406 | 109.703 |

| Large standalone file control | Unit | Prior | Candidate 1 | Candidate 4 configuration |
| --- | --- | ---: | ---: | ---: |
| First storage open | ms | 15.725 | 15.603 | 15.619 |

The file shapes are 131,075 × 48 packed cells for `large`, 32,771 ×
30 dense cells for `base-wide`, and 32,771 × 30 cells interleaving nullable
and dense columns for `base-mixed`. Within the matched four-participant
arms, the largest first open improves from 23.250 to 20.725 ms and repeated
open from 15.277 to 12.908 ms at nearly identical peak RSS. The `wide`
first file open increases from 5.405 to 6.185 ms. The `base-wide` peak RSS
increases from 22.219 to 25.375 MiB while its first file open improves.
The isolated codec-only and checksum-only arms improve the largest first
open further, and the combined arm has the lowest repeated time.

The `packed-sum` control incurs a higher first-call cost while improving
repeated calls. In `prefix-replay`, an extreme value defeats the conservative
signed bound, so the existing ordered replay adds the measured cost. The
explicit one-participant filtered sum shows a smaller regression. Small
mutation controls and their measured peaks are included in the raw tables.

## Reproduction

Export `7e32b54bc63594e65008616d718f71e152fbe53c` into separate source
roots and apply the composite-key, ordinal-permutation and preceding
adaptive-parallel campaign patches, in that order. Verify the preceding
source manifest on both trees. Apply `parallel-paths.patch` to the
candidate and verify this source manifest. Build native Release archives
with CMake, Ninja and the pinned formatter. Build the matching C++ probes
using the existing engine probe helper with each tree and archive set.

    python3 probes/run_parallel_reduction.py PRIOR CANDIDATE OUT --pairs 5
    python3 probes/run_parallel_join.py PRIOR CANDIDATE OUT --pairs 7
    python3 probes/run_typed_write.py PRIOR CANDIDATE OUT --pairs 5
    python3 probes/run_catalog_reopen_refinement.py PRIOR CANDIDATE OUT --pairs 5 --scratch SCRATCH
    python3 probes/run_catalog_reopen_refinement.py PRIOR CANDIDATE OUT --pairs 7 --scratch SCRATCH --shape large --phase file-modes --phase storage

[Composite patch](../composite-primary-key-local-2026-12-06/composite-candidate.patch) ·
[Permutation patch](../native-key-permutation-local-2026-12-06/key-permutation.patch) ·
[Preceding campaign](../native-adaptive-parallel-local-2026-12-06/README.md) ·
[Probe build helper](../native-rationalized-rss-local-2026-12-05/probes) ·
[Candidate patch](parallel-paths.patch) · [Source digests](SOURCE_SHA256SUMS) ·
[Environment](environment.txt) · [Executables](executables.sha256)

The accepted observations are available from the published archive.

- [Reduction samples](https://github.com/gipidevdor/GlifiStore/blob/5c23115931bee0b995cea1f1f4d99c6ce8c71dea/engineering/evidence/native-parallel-paths-local-2026-12-06/reduction-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/5c23115931bee0b995cea1f1f4d99c6ce8c71dea/engineering/evidence/native-parallel-paths-local-2026-12-06/reduction-summary.csv)
- [JOIN samples](https://github.com/gipidevdor/GlifiStore/blob/5c23115931bee0b995cea1f1f4d99c6ce8c71dea/engineering/evidence/native-parallel-paths-local-2026-12-06/parallel-join-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/5c23115931bee0b995cea1f1f4d99c6ce8c71dea/engineering/evidence/native-parallel-paths-local-2026-12-06/parallel-join-summary.csv)
- [Typed write samples](https://github.com/gipidevdor/GlifiStore/blob/5c23115931bee0b995cea1f1f4d99c6ce8c71dea/engineering/evidence/native-parallel-paths-local-2026-12-06/typed-write-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/5c23115931bee0b995cea1f1f4d99c6ce8c71dea/engineering/evidence/native-parallel-paths-local-2026-12-06/typed-write-summary.csv)
- [Catalog reopen samples](https://github.com/gipidevdor/GlifiStore/blob/5c23115931bee0b995cea1f1f4d99c6ce8c71dea/engineering/evidence/native-parallel-paths-local-2026-12-06/catalog-reopen-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/5c23115931bee0b995cea1f1f4d99c6ce8c71dea/engineering/evidence/native-parallel-paths-local-2026-12-06/catalog-reopen-summary.csv)
- [Isolated reopen controls](https://github.com/gipidevdor/GlifiStore/blob/5c23115931bee0b995cea1f1f4d99c6ce8c71dea/engineering/evidence/native-parallel-paths-local-2026-12-06/catalog-controls-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/5c23115931bee0b995cea1f1f4d99c6ce8c71dea/engineering/evidence/native-parallel-paths-local-2026-12-06/catalog-controls-summary.csv)

## Verification

Release and ASan/UBSan each passed 91 CTest entries. ThreadSanitizer passed
14 concurrency entries and the separate competing writer fault. The installed
package consumer passed. The cases include signed zero, NULL extrema,
intermediate signed overflow with later compensation, matched join limits,
long TEXT work boundaries and byte-exact corruption and redo precedence.

[Release](release-tests.log) · [ASan/UBSan](sanitizers-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Installed consumer](installed-consumer.log)
