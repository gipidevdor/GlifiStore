# Checked BIGINT-pair index refinement, reopen profile

27 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these three scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

The original reopen profile issues no query after acknowledgement until the owner closes and reopens.

## 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 12.0973 | 12.9880 | 11.6757 | 1.0706 | 1.1124 |
| reopen_ms | 0.2841 | 0.2387 | 0.4544 | 0.8284 | 0.5496 |
| hit_us | 17.0420 | 16.8545 | 5.8545 | 0.9804 | 2.8539 |
| miss_ms | 0.0022 | 0.0022 | 0.0051 | 0.9533 | 0.4129 |
| first_miss_ms | 0.1158 | 0.0936 | 0.0054 | 0.7853 | 17.4110 |
| later_miss_us | 1.7500 | 1.7920 | 4.9170 | 0.9766 | 0.3476 |
| update_prepare_ms | 1.8940 | 1.8067 | 0.0161 | 0.9929 | 121.5465 |
| update_durable_ms | 16.3456 | 16.1418 | 12.0454 | 0.9875 | 1.4089 |
| delete_prepare_ms | 1.5936 | 1.3680 | 0.0188 | 0.8500 | 75.4361 |
| delete_durable_ms | 11.4074 | 10.6500 | 11.9950 | 0.9344 | 0.8793 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5625 | 0.5000 | 0.0391 | 0.8889 | 12.8000 |
| peak_rss_mib | 8.6094 | 8.7188 | 7.0938 | 1.0145 | 1.2291 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.9258 | 0.8125 | 0.2070 | 0.8776 | 3.9245 |

## 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 21.2760 | 19.1846 | 17.3822 | 0.8990 | 1.1004 |
| reopen_ms | 0.2004 | 0.2016 | 0.4258 | 0.9952 | 0.4684 |
| hit_us | 16.3130 | 15.3750 | 6.8335 | 0.9462 | 2.2847 |
| miss_ms | 0.0019 | 0.0020 | 0.0051 | 1.0558 | 0.4153 |
| first_miss_ms | 0.6058 | 0.5674 | 0.0054 | 0.9367 | 104.7055 |
| later_miss_us | 1.5420 | 1.6250 | 4.8750 | 0.9728 | 0.3333 |
| update_prepare_ms | 11.4363 | 11.6345 | 0.0162 | 1.0102 | 719.6476 |
| update_durable_ms | 17.9950 | 16.0587 | 10.1000 | 0.8924 | 1.5689 |
| delete_prepare_ms | 7.6673 | 7.9991 | 0.0140 | 1.0433 | 580.1257 |
| delete_durable_ms | 15.4250 | 10.4750 | 9.8822 | 0.6956 | 1.1032 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 2.0625 | 1.2500 | 0.2617 | 0.6061 | 4.7761 |
| peak_rss_mib | 10.5000 | 10.5625 | 7.4375 | 1.0060 | 1.4202 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 5.5312 | 3.7969 | 0.6367 | 0.6864 | 5.9632 |

## 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 96.5202 | 97.2741 | 76.6282 | 1.0174 | 1.2659 |
| reopen_ms | 0.2480 | 0.2812 | 0.4820 | 0.9798 | 0.5835 |
| hit_us | 15.4580 | 15.2915 | 6.9375 | 0.9892 | 2.2252 |
| miss_ms | 0.0025 | 0.0035 | 0.0051 | 1.5887 | 0.6747 |
| first_miss_ms | 5.8245 | 5.7302 | 0.0080 | 0.9928 | 710.3794 |
| later_miss_us | 1.6250 | 1.8750 | 4.9580 | 1.1538 | 0.3782 |
| update_prepare_ms | 112.1852 | 110.2528 | 0.0208 | 0.9828 | 5,291.9627 |
| update_durable_ms | 46.8188 | 17.1505 | 10.8651 | 0.3506 | 1.5777 |
| delete_prepare_ms | 70.1688 | 70.2041 | 0.0157 | 1.0047 | 4,481.3051 |
| delete_durable_ms | 53.3534 | 14.4504 | 10.0118 | 0.2730 | 1.2832 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 17.0625 | 8.7500 | 2.8750 | 0.5128 | 3.0435 |
| peak_rss_mib | 14.3750 | 14.3750 | 9.5469 | 0.9989 | 1.5041 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 65.7695 | 41.0352 | 5.9141 | 0.6239 | 6.9386 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-summary.csv) · [Commands](pair-commands.jsonl) · [Environment](pair-environment.json).
