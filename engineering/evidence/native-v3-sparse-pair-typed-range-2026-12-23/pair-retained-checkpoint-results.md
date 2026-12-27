# Checked BIGINT-pair index refinement, retained-checkpoint profile

36 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

After reopening and completing the original read probes, a transaction executes an exact missing-pair DELETE and rolls back. That separate setup latency includes checkpoint admission and the absent mutation. The subsequent timed successful mutations reuse the retained owner, with unchanged persistent extent before their start. Compare within this profile.

## 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 1.6505 | 0.4676 | 0.0122 | 0.2827 | 38.3014 |
| load_ms | 12.9925 | 13.8727 | 12.0258 | 0.9264 | 1.0740 |
| reopen_ms | 0.2110 | 0.2233 | 0.4477 | 1.0163 | 0.5238 |
| hit_us | 14.6665 | 14.7500 | 5.8540 | 1.0057 | 2.5196 |
| miss_ms | 0.0018 | 0.0019 | 0.0051 | 1.0458 | 0.3756 |
| first_miss_ms | 0.0836 | 0.0815 | 0.0053 | 1.0005 | 15.5238 |
| later_miss_us | 1.5000 | 1.5420 | 4.9170 | 1.0000 | 0.3136 |
| update_prepare_ms | 1.0794 | 0.0631 | 0.0149 | 0.0584 | 4.0111 |
| update_durable_ms | 15.3521 | 11.2602 | 11.0178 | 0.8526 | 1.0281 |
| delete_prepare_ms | 1.2124 | 0.1051 | 0.0182 | 0.0867 | 5.8193 |
| delete_durable_ms | 10.7330 | 10.8873 | 10.0490 | 1.0116 | 0.9922 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5000 | 0.5156 | 0.0391 | 1.0312 | 13.2000 |
| peak_rss_mib | 8.7500 | 8.6719 | 7.0781 | 0.9911 | 1.2235 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.8438 | 0.7812 | 0.2070 | 0.9259 | 3.7736 |

## 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 11.8231 | 3.8571 | 0.0125 | 0.3281 | 311.1494 |
| load_ms | 21.0567 | 19.7481 | 15.8507 | 0.9379 | 1.2459 |
| reopen_ms | 0.2154 | 0.2110 | 0.4230 | 0.9799 | 0.4779 |
| hit_us | 16.6875 | 15.9995 | 6.8755 | 0.9973 | 2.2309 |
| miss_ms | 0.0019 | 0.0021 | 0.0049 | 1.0754 | 0.4127 |
| first_miss_ms | 0.6093 | 0.5887 | 0.0055 | 0.9662 | 106.2460 |
| later_miss_us | 1.5830 | 1.5830 | 4.9170 | 1.0266 | 0.3226 |
| update_prepare_ms | 7.7540 | 0.0580 | 0.0167 | 0.0075 | 3.4622 |
| update_durable_ms | 14.8024 | 11.0946 | 10.9574 | 0.7495 | 0.9684 |
| delete_prepare_ms | 7.7410 | 0.0948 | 0.0188 | 0.0125 | 4.8405 |
| delete_durable_ms | 10.5036 | 10.9238 | 11.9949 | 1.0630 | 0.9084 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 1.2500 | 1.2656 | 0.2617 | 1.0125 | 4.8358 |
| peak_rss_mib | 10.5312 | 10.4844 | 7.4531 | 0.9955 | 1.4088 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 4.2773 | 2.8711 | 0.6367 | 0.6712 | 4.5092 |

## 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 113.7753 | 40.6042 | 0.0114 | 0.3569 | 3,495.1498 |
| load_ms | 101.8208 | 98.8355 | 76.2412 | 0.9730 | 1.2964 |
| reopen_ms | 0.2837 | 0.2740 | 0.4954 | 0.9670 | 0.5532 |
| hit_us | 15.6875 | 15.4995 | 7.1250 | 0.9813 | 2.1754 |
| miss_ms | 0.0025 | 0.0026 | 0.0051 | 0.9691 | 0.4807 |
| first_miss_ms | 5.8407 | 5.8672 | 0.0073 | 1.0050 | 755.9194 |
| later_miss_us | 1.7920 | 1.7080 | 5.0420 | 0.9531 | 0.3202 |
| update_prepare_ms | 71.0593 | 0.0673 | 0.0172 | 0.0009 | 4.0244 |
| update_durable_ms | 18.1866 | 16.9169 | 8.9244 | 0.9097 | 1.9034 |
| delete_prepare_ms | 73.3593 | 0.1033 | 0.0138 | 0.0014 | 7.3533 |
| delete_durable_ms | 12.4716 | 8.9504 | 11.0334 | 0.7584 | 0.8958 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 8.7500 | 8.7656 | 2.8750 | 1.0018 | 3.0489 |
| peak_rss_mib | 14.4375 | 14.3281 | 9.5625 | 0.9924 | 1.4976 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 46.2500 | 30.6055 | 5.9141 | 0.6617 | 5.1750 |

## 1,000,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 1,184.2941 | 480.7812 | 0.0134 | 0.4055 | 35,791.2940 |
| load_ms | 797.1475 | 785.2042 | 723.8506 | 0.9872 | 1.0792 |
| reopen_ms | 0.3193 | 0.3079 | 0.6179 | 0.9644 | 0.4983 |
| hit_us | 20.6045 | 20.3750 | 7.6245 | 0.9847 | 2.7324 |
| miss_ms | 0.0100 | 0.0079 | 0.0050 | 0.8119 | 1.5744 |
| first_miss_ms | 62.4020 | 60.1835 | 0.0057 | 0.9644 | 10,466.7028 |
| later_miss_us | 1.9580 | 2.0840 | 5.0420 | 1.0000 | 0.4066 |
| update_prepare_ms | 695.7399 | 0.1071 | 0.0206 | 0.0002 | 4.7428 |
| update_durable_ms | 21.4724 | 14.5116 | 11.0198 | 0.6758 | 1.3169 |
| delete_prepare_ms | 705.5438 | 0.1072 | 0.0229 | 0.0002 | 4.7965 |
| delete_durable_ms | 16.8420 | 11.9054 | 10.9485 | 0.6998 | 1.1665 |
| loaded_mib | 83.7344 | 83.7344 | 29.3867 | 1.0000 | 2.8494 |
| mutated_mib | 84.0469 | 84.0625 | 29.3867 | 1.0002 | 2.8606 |
| peak_rss_mib | 14.4219 | 14.4219 | 9.5312 | 1.0000 | 1.5148 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 377.0117 | 219.7109 | 85.3047 | 0.5828 | 2.5756 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair-retained-checkpoint-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair-retained-checkpoint-summary.csv) · [Commands](pair-retained-checkpoint-commands.jsonl) · [Environment](pair-retained-checkpoint-environment.json).
