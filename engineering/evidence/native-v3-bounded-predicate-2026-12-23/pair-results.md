# Checked BIGINT-pair index refinement

27 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these three scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

## 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 13.9407 | 13.0988 | 11.2092 | 0.9413 | 1.2106 |
| reopen_ms | 0.2736 | 0.2090 | 0.4609 | 1.0354 | 0.4863 |
| hit_us | 25.5000 | 15.1040 | 5.7080 | 0.5705 | 2.6655 |
| miss_ms | 0.1551 | 0.0029 | 0.0051 | 0.0189 | 0.6077 |
| first_miss_ms | 0.1695 | 0.0788 | 0.0052 | 0.4648 | 15.1261 |
| later_miss_us | 155.0410 | 2.1670 | 5.0000 | 0.0119 | 0.4522 |
| update_prepare_ms | 1.7135 | 1.6042 | 0.0151 | 0.9362 | 115.1733 |
| update_durable_ms | 15.6672 | 15.0623 | 10.9560 | 0.9909 | 1.4170 |
| delete_prepare_ms | 1.2384 | 1.2527 | 0.0169 | 0.9863 | 72.3827 |
| delete_durable_ms | 10.8613 | 9.9825 | 10.9868 | 0.9191 | 0.9086 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.6406 | 0.5625 | 0.0391 | 0.8780 | 14.4000 |
| peak_rss_mib | 8.4062 | 8.6094 | 7.0938 | 1.0260 | 1.2137 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 1.0547 | 0.9258 | 0.2070 | 0.8778 | 4.4717 |

## 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 22.2150 | 22.2534 | 18.6959 | 1.0017 | 1.1576 |
| reopen_ms | 0.2092 | 0.2090 | 0.4358 | 0.9978 | 0.4772 |
| hit_us | 26.8960 | 16.1665 | 6.8960 | 0.5843 | 2.3443 |
| miss_ms | 1.2875 | 0.0022 | 0.0050 | 0.0017 | 0.4435 |
| first_miss_ms | 1.3279 | 0.5988 | 0.0054 | 0.4504 | 109.7089 |
| later_miss_us | 1,284.9170 | 1.6670 | 4.9170 | 0.0013 | 0.3419 |
| update_prepare_ms | 11.7405 | 11.7548 | 0.0174 | 1.0134 | 689.7674 |
| update_durable_ms | 17.8605 | 18.6298 | 9.9594 | 1.0431 | 1.8943 |
| delete_prepare_ms | 7.7699 | 8.0059 | 0.0185 | 1.0123 | 433.1216 |
| delete_durable_ms | 13.1207 | 14.0886 | 10.8988 | 1.1305 | 1.2938 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 2.8906 | 2.0625 | 0.2617 | 0.7135 | 7.8806 |
| peak_rss_mib | 10.2812 | 10.5000 | 7.4062 | 1.0213 | 1.4237 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 7.2812 | 5.5312 | 0.6367 | 0.7597 | 8.6871 |

## 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 100.9419 | 100.7887 | 75.6671 | 1.0249 | 1.3316 |
| reopen_ms | 0.2752 | 0.2816 | 0.4963 | 1.0428 | 0.5689 |
| hit_us | 27.6040 | 15.7085 | 7.1040 | 0.5690 | 2.2111 |
| miss_ms | 12.7964 | 0.0027 | 0.0052 | 0.0002 | 0.5218 |
| first_miss_ms | 13.2449 | 5.7215 | 0.0077 | 0.4299 | 742.2861 |
| later_miss_us | 12,663.4580 | 1.6250 | 5.0840 | 0.0001 | 0.3250 |
| update_prepare_ms | 111.6583 | 112.2493 | 0.0191 | 1.0029 | 6,111.7574 |
| update_durable_ms | 45.6040 | 49.1596 | 11.7801 | 1.0780 | 4.1731 |
| delete_prepare_ms | 72.2365 | 72.6057 | 0.0184 | 1.0051 | 3,971.5027 |
| delete_durable_ms | 48.4854 | 54.1071 | 9.9250 | 1.1127 | 5.4651 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 25.3906 | 17.0625 | 2.8750 | 0.6720 | 5.9348 |
| peak_rss_mib | 14.1406 | 14.3594 | 9.5312 | 1.0176 | 1.5066 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 90.5195 | 65.7695 | 5.9141 | 0.7266 | 11.1209 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/pair-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/pair-summary.csv) · [Commands](pair-commands.jsonl) · [Environment](pair-environment.json).
