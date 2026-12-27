# Checked BIGINT-pair index refinement, retained-checkpoint profile

36 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

After reopening and completing the original read probes, a transaction executes an exact missing-pair DELETE and rolls back. That separate setup latency includes checkpoint admission and the absent mutation. The subsequent timed successful mutations reuse the retained owner, with unchanged persistent extent before their start. Compare within this profile.

## 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 0.1821 | 0.1879 | 0.0135 | 1.0632 | 13.9167 |
| load_ms | 12.8639 | 12.8760 | 11.5750 | 0.9430 | 1.1124 |
| reopen_ms | 0.2118 | 0.2028 | 0.5232 | 0.9573 | 0.3775 |
| hit_us | 14.4170 | 14.7290 | 5.9165 | 1.0216 | 2.5340 |
| miss_ms | 0.0019 | 0.0018 | 0.0052 | 1.0243 | 0.3441 |
| first_miss_ms | 0.0914 | 0.0676 | 0.0053 | 0.8242 | 12.7708 |
| later_miss_us | 1.4590 | 1.5420 | 5.0830 | 1.0890 | 0.3009 |
| update_prepare_ms | 0.0591 | 0.0623 | 0.0150 | 1.0536 | 4.3714 |
| update_durable_ms | 12.7487 | 11.7857 | 10.8404 | 0.9870 | 1.0872 |
| delete_prepare_ms | 0.0843 | 0.0822 | 0.0131 | 0.9599 | 8.6154 |
| delete_durable_ms | 10.8765 | 11.7937 | 10.0698 | 1.0980 | 1.1712 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5156 | 0.5156 | 0.0391 | 1.0000 | 13.2000 |
| peak_rss_mib | 8.7031 | 8.7031 | 7.0469 | 1.0018 | 1.2373 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.7812 | 0.7812 | 0.2070 | 1.0000 | 3.7736 |

## 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 0.8022 | 0.7599 | 0.0121 | 0.9408 | 65.6804 |
| load_ms | 22.0326 | 20.9279 | 18.0847 | 0.9465 | 1.1532 |
| reopen_ms | 0.2090 | 0.2060 | 0.5375 | 0.9858 | 0.3833 |
| hit_us | 16.5000 | 15.4795 | 6.8330 | 0.9230 | 2.2363 |
| miss_ms | 0.0023 | 0.0021 | 0.0050 | 0.9008 | 0.4166 |
| first_miss_ms | 0.6123 | 0.4264 | 0.0054 | 0.6834 | 77.5892 |
| later_miss_us | 1.7500 | 1.5830 | 4.9580 | 0.8806 | 0.3247 |
| update_prepare_ms | 0.0633 | 0.0542 | 0.0143 | 0.8553 | 4.1011 |
| update_durable_ms | 14.4648 | 11.7088 | 10.8936 | 0.9616 | 1.0027 |
| delete_prepare_ms | 0.0937 | 0.0946 | 0.0089 | 1.0262 | 10.7591 |
| delete_durable_ms | 10.0292 | 9.9646 | 11.0489 | 1.0169 | 0.8973 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 1.2656 | 1.2656 | 0.2617 | 1.0000 | 4.8358 |
| peak_rss_mib | 10.4844 | 10.5000 | 7.4219 | 1.0030 | 1.4147 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 2.8711 | 2.8711 | 0.6367 | 1.0000 | 4.5092 |

## 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 7.3720 | 7.3307 | 0.0130 | 0.9944 | 565.7284 |
| load_ms | 103.6055 | 101.5171 | 77.1329 | 0.9514 | 1.3004 |
| reopen_ms | 0.2793 | 0.2778 | 0.5112 | 0.9906 | 0.5327 |
| hit_us | 15.3130 | 15.7505 | 7.4370 | 1.0163 | 2.1179 |
| miss_ms | 0.0023 | 0.0026 | 0.0053 | 1.1263 | 0.4942 |
| first_miss_ms | 5.8883 | 4.3751 | 0.0080 | 0.7529 | 554.1406 |
| later_miss_us | 1.7080 | 1.7090 | 5.0830 | 1.0006 | 0.3223 |
| update_prepare_ms | 0.0683 | 0.0668 | 0.0180 | 1.0781 | 3.7043 |
| update_durable_ms | 15.1908 | 15.8691 | 10.8081 | 1.0311 | 1.4683 |
| delete_prepare_ms | 0.0900 | 0.0887 | 0.0147 | 0.9861 | 6.0337 |
| delete_durable_ms | 10.9860 | 10.8953 | 10.7163 | 0.9156 | 1.0009 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 8.7656 | 8.7656 | 2.8750 | 1.0000 | 3.0489 |
| peak_rss_mib | 14.3438 | 14.3281 | 9.5312 | 1.0011 | 1.5041 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 30.6055 | 30.6055 | 5.9141 | 1.0000 | 5.1750 |

## 1,000,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 80.3553 | 80.1037 | 0.0133 | 0.9969 | 6,026.9136 |
| load_ms | 807.7009 | 798.4565 | 718.9388 | 0.9928 | 1.1100 |
| reopen_ms | 0.3089 | 0.3044 | 0.6265 | 0.9656 | 0.5036 |
| hit_us | 20.2915 | 20.4165 | 7.9375 | 1.0062 | 2.6299 |
| miss_ms | 0.0098 | 0.0120 | 0.0051 | 1.2830 | 2.3593 |
| first_miss_ms | 64.3245 | 47.3324 | 0.0058 | 0.7358 | 8,173.4445 |
| later_miss_us | 1.9580 | 1.9170 | 5.0000 | 0.9791 | 0.3834 |
| update_prepare_ms | 0.1141 | 0.1161 | 0.0211 | 1.0175 | 5.6982 |
| update_durable_ms | 15.8690 | 16.8876 | 11.8490 | 1.0624 | 1.4229 |
| delete_prepare_ms | 0.1283 | 0.1066 | 0.0177 | 0.8543 | 6.4156 |
| delete_durable_ms | 10.8717 | 10.8943 | 10.0760 | 1.0037 | 1.1039 |
| loaded_mib | 83.7344 | 83.7344 | 29.3867 | 1.0000 | 2.8494 |
| mutated_mib | 84.0625 | 84.0625 | 29.3867 | 1.0000 | 2.8606 |
| peak_rss_mib | 14.4375 | 14.4062 | 9.5312 | 0.9978 | 1.5115 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 219.7109 | 219.7109 | 85.3047 | 1.0000 | 2.5756 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-retained-checkpoint-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-retained-checkpoint-summary.csv) · [Commands](pair-retained-checkpoint-commands.jsonl) · [Environment](pair-retained-checkpoint-environment.json).
