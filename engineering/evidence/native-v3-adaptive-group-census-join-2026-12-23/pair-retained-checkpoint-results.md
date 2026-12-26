# Checked BIGINT-pair index refinement, retained-checkpoint profile

36 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

After reopening and completing the original read probes, a transaction executes an exact missing-pair DELETE and rolls back. That separate setup latency includes checkpoint admission and the absent mutation. The subsequent timed successful mutations reuse the retained owner, with unchanged persistent extent before their start. Compare within this profile.

## 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 0.4640 | 0.1698 | 0.0117 | 0.3669 | 14.9371 |
| load_ms | 11.9285 | 10.9697 | 12.1190 | 0.9251 | 0.9791 |
| reopen_ms | 0.2188 | 0.2100 | 0.4510 | 0.9602 | 0.4632 |
| hit_us | 14.6045 | 14.5415 | 5.8120 | 0.9957 | 2.5020 |
| miss_ms | 0.0018 | 0.0018 | 0.0050 | 1.0474 | 0.3644 |
| first_miss_ms | 0.0826 | 0.0778 | 0.0052 | 0.9744 | 15.0000 |
| later_miss_us | 1.4580 | 1.5830 | 4.8750 | 1.0553 | 0.3247 |
| update_prepare_ms | 0.0646 | 0.0621 | 0.0163 | 0.9498 | 3.8135 |
| update_durable_ms | 11.3737 | 11.6545 | 10.9869 | 1.0343 | 1.0608 |
| delete_prepare_ms | 0.0915 | 0.0937 | 0.0196 | 1.0396 | 4.8554 |
| delete_durable_ms | 9.9038 | 9.9627 | 11.8325 | 1.1116 | 0.9081 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5156 | 0.5156 | 0.0391 | 1.0000 | 13.2000 |
| peak_rss_mib | 8.6406 | 8.6406 | 7.0625 | 0.9964 | 1.2181 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.7812 | 0.7812 | 0.2070 | 1.0000 | 3.7736 |

## 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 3.8379 | 0.7861 | 0.0135 | 0.2048 | 55.9648 |
| load_ms | 20.8658 | 20.9570 | 16.8870 | 1.0044 | 1.2410 |
| reopen_ms | 0.2126 | 0.2057 | 0.4333 | 0.9675 | 0.4943 |
| hit_us | 16.2085 | 15.5625 | 7.3335 | 0.9782 | 2.1970 |
| miss_ms | 0.0020 | 0.0020 | 0.0050 | 1.0441 | 0.4017 |
| first_miss_ms | 0.6085 | 0.6091 | 0.0055 | 1.0081 | 109.9107 |
| later_miss_us | 1.7080 | 1.5840 | 5.0000 | 1.0273 | 0.3166 |
| update_prepare_ms | 0.0619 | 0.0616 | 0.0178 | 0.9979 | 3.4613 |
| update_durable_ms | 12.3977 | 11.4551 | 11.0297 | 0.9240 | 1.1371 |
| delete_prepare_ms | 0.0948 | 0.0937 | 0.0135 | 1.0312 | 6.5137 |
| delete_durable_ms | 10.0260 | 8.9825 | 11.0360 | 0.7691 | 0.8139 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 1.2656 | 1.2656 | 0.2617 | 1.0000 | 4.8358 |
| peak_rss_mib | 10.4844 | 10.4844 | 7.4219 | 1.0000 | 1.4126 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 2.8711 | 2.8711 | 0.6367 | 1.0000 | 4.5092 |

## 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 41.2752 | 7.3553 | 0.0131 | 0.1833 | 585.9703 |
| load_ms | 102.2485 | 100.1935 | 77.5357 | 1.0134 | 1.3442 |
| reopen_ms | 0.2717 | 0.2811 | 0.4680 | 1.0486 | 0.6214 |
| hit_us | 15.4165 | 15.1465 | 7.0625 | 0.9892 | 2.1638 |
| miss_ms | 0.0026 | 0.0035 | 0.0051 | 1.2943 | 0.6871 |
| first_miss_ms | 5.8683 | 5.9414 | 0.0080 | 1.0125 | 746.5030 |
| later_miss_us | 1.5830 | 1.9160 | 4.9170 | 1.1113 | 0.3897 |
| update_prepare_ms | 0.0661 | 0.0658 | 0.0173 | 1.0183 | 3.8844 |
| update_durable_ms | 15.2145 | 15.3727 | 9.8683 | 1.0120 | 1.5046 |
| delete_prepare_ms | 0.0954 | 0.0833 | 0.0198 | 0.8498 | 4.4278 |
| delete_durable_ms | 9.8771 | 10.0203 | 10.9959 | 1.0145 | 0.9113 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 8.7656 | 8.7656 | 2.8750 | 1.0000 | 3.0489 |
| peak_rss_mib | 14.2812 | 14.3750 | 9.5156 | 1.0066 | 1.5107 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 30.6055 | 30.6055 | 5.9141 | 1.0000 | 5.1750 |

## 1,000,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 474.3888 | 70.9223 | 0.0120 | 0.1495 | 5,849.2577 |
| load_ms | 810.7733 | 804.9689 | 711.2848 | 1.0010 | 1.1238 |
| reopen_ms | 0.2970 | 0.2557 | 0.5611 | 0.7940 | 0.4558 |
| hit_us | 20.7705 | 20.2295 | 7.2915 | 0.9779 | 2.7744 |
| miss_ms | 0.0108 | 0.0086 | 0.0051 | 0.8344 | 1.6748 |
| first_miss_ms | 62.2169 | 57.5813 | 0.0057 | 0.9304 | 10,236.6816 |
| later_miss_us | 2.0830 | 2.0420 | 5.0000 | 0.9803 | 0.4050 |
| update_prepare_ms | 0.1050 | 0.0971 | 0.0183 | 0.9747 | 5.2978 |
| update_durable_ms | 15.9888 | 15.7387 | 12.2226 | 0.9468 | 1.3442 |
| delete_prepare_ms | 0.1034 | 0.1089 | 0.0237 | 1.0635 | 4.5923 |
| delete_durable_ms | 11.7325 | 12.8569 | 10.9445 | 1.1526 | 1.2492 |
| loaded_mib | 83.7344 | 83.7344 | 29.3867 | 1.0000 | 2.8494 |
| mutated_mib | 84.0625 | 84.0625 | 29.3867 | 1.0000 | 2.8606 |
| peak_rss_mib | 14.3438 | 14.3750 | 9.5312 | 1.0011 | 1.5066 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 219.7109 | 219.7109 | 85.3047 | 1.0000 | 2.5756 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-retained-checkpoint-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-retained-checkpoint-summary.csv) · [Commands](pair-retained-checkpoint-commands.jsonl) · [Environment](pair-retained-checkpoint-environment.json).
