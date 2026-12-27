# Checked dense row-page reclamation

24 accepted native observations at four scales with thirty columns, three alternating paired processes per scale.
Each pair starts as byte-identical copies of the prior checkpointed seed. The first maintenance reclaims unreachable pages from a deleted overflow table. A point UPDATE of the measured table changes one exact cell with an older snapshot pinned. Maintenance must reject while that snapshot remains live, and releasing it permits the second reclamation. A disjoint 1-MiB INSERT follows and creates the third reclamation boundary. Each timed successful maintenance includes its explicit durable checkpoint. UPDATE, pinned read, transaction release and INSERT are outside these intervals. Every cell and the disjoint payload is checked after reopen, and exact final main bytes, extents, reclaimed counts and empty sidecar must match the predecessor for every paired observation.
The pinned control measures the rejected operation alone. Attributed I/O and peak process RSS retain native counter scope; RSS accumulates earlier process work. The native reader-count witness is separate instrumented evidence. The two arms use identical single-writer group-disabled preferences. The comparison reference is the exact prior engine, since the current operation has its own page-credit and snapshot contract.

| Rows | Cold prior (ms) | Cold candidate (ms) | Same-table prior (ms) | Same-table candidate (ms) | Disjoint prior (ms) | Disjoint candidate (ms) | Reclaimed cold / same / disjoint |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 128 | 17.995 | 23.416 | 12.617 | 12.860 | 14.545 | 14.868 | 255/2/72 |
| 10,000 | 25.419 | 21.447 | 15.926 | 13.034 | 13.532 | 13.615 | 255/2/72 |
| 100,000 | 59.536 | 28.839 | 47.638 | 13.921 | 14.718 | 13.739 | 255/2/72 |
| 999,999 | 399.392 | 101.761 | 375.237 | 44.783 | 14.589 | 12.653 | 255/2/72 |

## 128 rows

| Boundary | Metric | Unit | Prior | Candidate | Paired candidate/prior [min, max] |
| --- | --- | --- | ---: | ---: | ---: |
| Cold census | wall_ns | ms | 17.995 | 23.416 | 1.310 [0.974, 1.472] |
| Cold census | cpu_total_ns | ms | 3.363 | 3.878 | 1.297 [0.905, 1.309] |
| Cold census | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| Cold census | disk_write_bytes | MiB | 8.023 | 8.023 | 1.000 [1.000, 1.000] |
| Cold census | peak_rss_bytes | MiB | 10.219 | 10.141 | 0.992 [0.991, 0.994] |
| After same-table point UPDATE | wall_ns | ms | 12.617 | 12.860 | 1.004 [0.944, 1.063] |
| After same-table point UPDATE | cpu_total_ns | ms | 1.236 | 1.300 | 1.052 [0.914, 1.091] |
| After same-table point UPDATE | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After same-table point UPDATE | disk_write_bytes | MiB | 0.066 | 0.066 | 1.000 [1.000, 1.000] |
| After same-table point UPDATE | peak_rss_bytes | MiB | 11.516 | 11.438 | 0.993 [0.992, 0.997] |
| After disjoint INSERT | wall_ns | ms | 14.545 | 14.868 | 1.008 [0.719, 1.058] |
| After disjoint INSERT | cpu_total_ns | ms | 2.189 | 2.320 | 0.980 [0.966, 1.260] |
| After disjoint INSERT | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After disjoint INSERT | disk_write_bytes | MiB | 2.301 | 2.301 | 1.000 [1.000, 1.000] |
| After disjoint INSERT | peak_rss_bytes | MiB | 18.766 | 18.672 | 0.995 [0.994, 0.998] |
| Pinned-snapshot rejection | pinned_reject_ns | µs | 6.125 | 1.750 | 0.372 [0.272, 0.589] |

## 10,000 rows

| Boundary | Metric | Unit | Prior | Candidate | Paired candidate/prior [min, max] |
| --- | --- | --- | ---: | ---: | ---: |
| Cold census | wall_ns | ms | 25.419 | 21.447 | 0.844 [0.772, 0.989] |
| Cold census | cpu_total_ns | ms | 7.117 | 3.527 | 0.484 [0.470, 0.573] |
| Cold census | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| Cold census | disk_write_bytes | MiB | 8.023 | 8.023 | 1.000 [1.000, 1.000] |
| Cold census | peak_rss_bytes | MiB | 10.297 | 10.188 | 0.989 [0.989, 0.992] |
| After same-table point UPDATE | wall_ns | ms | 15.926 | 13.034 | 0.821 [0.699, 0.822] |
| After same-table point UPDATE | cpu_total_ns | ms | 4.860 | 1.437 | 0.296 [0.253, 0.355] |
| After same-table point UPDATE | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After same-table point UPDATE | disk_write_bytes | MiB | 0.066 | 0.066 | 1.000 [1.000, 1.000] |
| After same-table point UPDATE | peak_rss_bytes | MiB | 11.641 | 11.594 | 0.995 [0.993, 0.999] |
| After disjoint INSERT | wall_ns | ms | 13.532 | 13.615 | 1.006 [0.817, 1.226] |
| After disjoint INSERT | cpu_total_ns | ms | 2.025 | 1.864 | 0.926 [0.803, 1.083] |
| After disjoint INSERT | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After disjoint INSERT | disk_write_bytes | MiB | 2.301 | 2.301 | 1.000 [1.000, 1.000] |
| After disjoint INSERT | peak_rss_bytes | MiB | 18.906 | 18.828 | 0.998 [0.995, 0.998] |
| Pinned-snapshot rejection | pinned_reject_ns | µs | 1.417 | 1.334 | 0.941 [0.676, 1.029] |

## 100,000 rows

| Boundary | Metric | Unit | Prior | Candidate | Paired candidate/prior [min, max] |
| --- | --- | --- | ---: | ---: | ---: |
| Cold census | wall_ns | ms | 59.536 | 28.839 | 0.484 [0.479, 0.498] |
| Cold census | cpu_total_ns | ms | 40.887 | 10.945 | 0.262 [0.236, 0.268] |
| Cold census | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| Cold census | disk_write_bytes | MiB | 8.023 | 8.023 | 1.000 [1.000, 1.000] |
| Cold census | peak_rss_bytes | MiB | 10.297 | 10.328 | 1.003 [1.002, 1.005] |
| After same-table point UPDATE | wall_ns | ms | 47.638 | 13.921 | 0.303 [0.291, 0.324] |
| After same-table point UPDATE | cpu_total_ns | ms | 36.972 | 4.060 | 0.110 [0.105, 0.111] |
| After same-table point UPDATE | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After same-table point UPDATE | disk_write_bytes | MiB | 0.066 | 0.066 | 1.000 [1.000, 1.000] |
| After same-table point UPDATE | peak_rss_bytes | MiB | 11.609 | 11.734 | 1.011 [1.005, 1.012] |
| After disjoint INSERT | wall_ns | ms | 14.718 | 13.739 | 1.005 [0.819, 1.052] |
| After disjoint INSERT | cpu_total_ns | ms | 2.102 | 2.001 | 0.963 [0.812, 0.969] |
| After disjoint INSERT | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After disjoint INSERT | disk_write_bytes | MiB | 2.301 | 2.301 | 1.000 [1.000, 1.000] |
| After disjoint INSERT | peak_rss_bytes | MiB | 18.906 | 18.984 | 1.004 [1.002, 1.007] |
| Pinned-snapshot rejection | pinned_reject_ns | µs | 1.542 | 1.583 | 1.027 [1.026, 1.091] |

## 999,999 rows

| Boundary | Metric | Unit | Prior | Candidate | Paired candidate/prior [min, max] |
| --- | --- | --- | ---: | ---: | ---: |
| Cold census | wall_ns | ms | 399.392 | 101.761 | 0.255 [0.234, 0.256] |
| Cold census | cpu_total_ns | ms | 382.080 | 81.691 | 0.214 [0.199, 0.216] |
| Cold census | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| Cold census | disk_write_bytes | MiB | 8.023 | 8.023 | 1.000 [1.000, 1.000] |
| Cold census | peak_rss_bytes | MiB | 10.359 | 11.750 | 1.134 [1.134, 1.136] |
| After same-table point UPDATE | wall_ns | ms | 375.237 | 44.783 | 0.119 [0.108, 0.120] |
| After same-table point UPDATE | cpu_total_ns | ms | 363.253 | 33.991 | 0.094 [0.082, 0.094] |
| After same-table point UPDATE | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After same-table point UPDATE | disk_write_bytes | MiB | 0.066 | 0.066 | 1.000 [1.000, 1.000] |
| After same-table point UPDATE | peak_rss_bytes | MiB | 11.734 | 13.156 | 1.123 [1.120, 1.125] |
| After disjoint INSERT | wall_ns | ms | 14.589 | 12.653 | 0.929 [0.681, 0.933] |
| After disjoint INSERT | cpu_total_ns | ms | 2.143 | 2.187 | 1.021 [0.879, 1.054] |
| After disjoint INSERT | disk_read_bytes | MiB | 0.000 | 0.000 | — |
| After disjoint INSERT | disk_write_bytes | MiB | 2.312 | 2.301 | 0.995 [0.995, 0.995] |
| After disjoint INSERT | peak_rss_bytes | MiB | 18.969 | 20.375 | 1.074 [1.073, 1.075] |
| Pinned-snapshot rejection | pinned_reject_ns | µs | 1.750 | 2.500 | 1.429 [1.167, 1.794] |

[Accepted raw observations](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-summary.csv) · [Commands](dense-reclamation-commands.jsonl) · [Environment](dense-reclamation-environment.json).

The [additional small-control diagnostic](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-small-results.md) retains eight independent observations in four alternating 128-row pairs. They reproduce the exact selected address and pinned snapshot contract, with a cold wall-time median paired ratio of 1.124 and unchanged attributed write bytes. The original 1.310 cold control remains visible above.
