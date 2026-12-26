# Checked BIGINT-pair index refinement, reopen profile

36 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

The original reopen profile issues no query after acknowledgement until the owner closes and reopens, with no untimed write admission before the measured UPDATE.

## 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 13.0265 | 13.4218 | 12.8897 | 0.9894 | 1.0685 |
| reopen_ms | 0.2333 | 0.2096 | 0.4473 | 0.9118 | 0.4731 |
| hit_us | 14.6250 | 14.6665 | 5.7500 | 1.0049 | 2.5507 |
| miss_ms | 0.0019 | 0.0018 | 0.0050 | 0.9662 | 0.3617 |
| first_miss_ms | 0.0833 | 0.0824 | 0.0053 | 0.9885 | 15.5689 |
| later_miss_us | 1.5000 | 1.5000 | 4.9580 | 1.0240 | 0.3077 |
| update_prepare_ms | 1.6701 | 0.5355 | 0.0155 | 0.3206 | 35.9972 |
| update_durable_ms | 16.3713 | 11.5434 | 10.9163 | 0.7051 | 1.0439 |
| delete_prepare_ms | 1.2514 | 0.0845 | 0.0110 | 0.0675 | 7.4012 |
| delete_durable_ms | 10.8752 | 11.7287 | 10.9888 | 1.0261 | 0.9963 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5000 | 0.5156 | 0.0391 | 1.0312 | 13.2000 |
| peak_rss_mib | 8.7344 | 8.6719 | 7.0938 | 0.9964 | 1.2252 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.8125 | 0.7812 | 0.2070 | 0.9615 | 3.7736 |

## 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 22.1705 | 21.9146 | 18.0954 | 1.0303 | 1.2111 |
| reopen_ms | 0.2109 | 0.1998 | 0.4498 | 0.9473 | 0.4433 |
| hit_us | 15.6250 | 16.7500 | 7.0410 | 1.0165 | 2.3094 |
| miss_ms | 0.0021 | 0.0022 | 0.0049 | 1.0188 | 0.4463 |
| first_miss_ms | 0.6022 | 0.6012 | 0.0055 | 0.9983 | 111.0061 |
| later_miss_us | 1.6250 | 1.6250 | 4.8750 | 1.0538 | 0.3391 |
| update_prepare_ms | 12.1023 | 3.9228 | 0.0159 | 0.3241 | 247.1077 |
| update_durable_ms | 16.8798 | 12.0009 | 10.8119 | 0.7110 | 1.1520 |
| delete_prepare_ms | 8.2239 | 0.0845 | 0.0168 | 0.0103 | 4.9717 |
| delete_durable_ms | 11.8977 | 11.7309 | 11.0041 | 0.9106 | 1.0661 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 1.2500 | 1.2656 | 0.2617 | 1.0125 | 4.8358 |
| peak_rss_mib | 10.4688 | 10.5156 | 7.4219 | 1.0045 | 1.4177 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 3.7969 | 2.8711 | 0.6367 | 0.7562 | 4.5092 |

## 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 100.1615 | 101.0252 | 76.8413 | 1.0041 | 1.3250 |
| reopen_ms | 0.2890 | 0.2740 | 0.5006 | 0.9279 | 0.5284 |
| hit_us | 15.4790 | 15.2710 | 7.8540 | 0.9959 | 1.9444 |
| miss_ms | 0.0025 | 0.0024 | 0.0052 | 0.9262 | 0.4530 |
| first_miss_ms | 5.7979 | 5.8228 | 0.0079 | 1.0043 | 713.0531 |
| later_miss_us | 1.8330 | 1.7910 | 4.9580 | 0.9552 | 0.3614 |
| update_prepare_ms | 115.0357 | 40.6812 | 0.0201 | 0.3498 | 2,003.5208 |
| update_durable_ms | 17.0520 | 15.0843 | 11.7818 | 0.9046 | 1.2812 |
| delete_prepare_ms | 73.9466 | 0.0943 | 0.0182 | 0.0013 | 5.4488 |
| delete_durable_ms | 14.5756 | 11.8803 | 11.9698 | 0.8097 | 0.9920 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 8.7500 | 8.7656 | 2.8750 | 1.0018 | 3.0489 |
| peak_rss_mib | 14.3594 | 14.3594 | 9.5625 | 0.9989 | 1.5016 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 41.0352 | 30.6055 | 5.9141 | 0.7458 | 5.1750 |

## 1,000,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 794.7765 | 815.8487 | 720.8765 | 1.0247 | 1.1317 |
| reopen_ms | 0.3083 | 0.3086 | 0.6419 | 1.0816 | 0.5030 |
| hit_us | 20.3545 | 20.5835 | 8.1460 | 1.0082 | 2.5192 |
| miss_ms | 0.0103 | 0.0103 | 0.0052 | 0.9960 | 1.9637 |
| first_miss_ms | 61.5598 | 61.7641 | 0.0057 | 1.0002 | 10,681.9814 |
| later_miss_us | 1.9580 | 2.0410 | 5.1250 | 1.0424 | 0.3937 |
| update_prepare_ms | 1,248.2574 | 478.4673 | 0.0248 | 0.3807 | 19,267.3979 |
| update_durable_ms | 20.8889 | 16.8549 | 10.9706 | 0.7584 | 1.4865 |
| delete_prepare_ms | 745.2573 | 0.1141 | 0.0201 | 0.0002 | 5.6688 |
| delete_durable_ms | 15.4880 | 11.8835 | 11.0060 | 0.7984 | 1.0743 |
| loaded_mib | 83.7344 | 83.7344 | 29.3867 | 1.0000 | 2.8494 |
| mutated_mib | 84.0469 | 84.0625 | 29.3867 | 1.0002 | 2.8606 |
| peak_rss_mib | 14.3906 | 14.4219 | 9.5781 | 1.0033 | 1.5057 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 324.5703 | 219.7109 | 85.3047 | 0.6769 | 2.5756 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair-summary.csv) · [Commands](pair-commands.jsonl) · [Environment](pair-environment.json).
