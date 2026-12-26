# Checked BIGINT-pair index refinement, reopen profile

36 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

The first miss uses the midpoint prefix. The following three use the first, third and fourth fifths. Every miss has trailing coordinate −1 and every two gaps have a live separator. The first report measures the complete initial census. The later trial median covers three different gaps on that same generation.

## 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 14.8358 | 13.8779 | 10.8344 | 0.9354 | 1.3097 |
| reopen_ms | 0.2340 | 0.2268 | 0.4870 | 0.8764 | 0.4727 |
| hit_us | 16.8750 | 14.6455 | 5.8330 | 0.8765 | 2.5470 |
| miss_ms | 0.0568 | 0.0023 | 0.0052 | 0.0334 | 0.4409 |
| first_miss_ms | 0.0750 | 0.0768 | 0.0053 | 0.8838 | 12.7208 |
| later_miss_us | 56.6670 | 1.7910 | 5.2090 | 0.0296 | 0.3411 |
| update_prepare_ms | 0.2438 | 0.2540 | 0.0182 | 0.8609 | 13.5741 |
| update_durable_ms | 12.4605 | 12.6397 | 10.9663 | 1.0095 | 1.0666 |
| delete_prepare_ms | 0.1084 | 0.0973 | 0.0134 | 0.9691 | 7.3428 |
| delete_durable_ms | 11.1540 | 11.8326 | 11.0076 | 0.9904 | 1.0749 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5156 | 0.5156 | 0.0391 | 1.0000 | 13.2000 |
| peak_rss_mib | 8.6875 | 8.6875 | 7.0469 | 0.9982 | 1.2350 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.7812 | 0.7812 | 0.2070 | 1.0000 | 3.7736 |

## 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 22.5456 | 20.8143 | 17.3313 | 0.9232 | 1.1714 |
| reopen_ms | 0.2053 | 0.1959 | 0.4988 | 0.9511 | 0.3914 |
| hit_us | 16.6045 | 16.4790 | 6.9585 | 0.9951 | 2.3896 |
| miss_ms | 0.4020 | 0.0097 | 0.0064 | 0.0242 | 1.5210 |
| first_miss_ms | 0.4550 | 0.4435 | 0.0054 | 0.9831 | 81.8795 |
| later_miss_us | 400.0830 | 9.6670 | 7.3750 | 0.0241 | 1.3220 |
| update_prepare_ms | 0.8260 | 0.8017 | 0.0165 | 0.9655 | 48.7149 |
| update_durable_ms | 12.5618 | 11.7395 | 9.9898 | 0.9346 | 1.1730 |
| delete_prepare_ms | 0.1002 | 0.0884 | 0.0128 | 0.8451 | 6.5651 |
| delete_durable_ms | 9.9661 | 9.9807 | 10.9613 | 1.0015 | 0.9081 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 1.2656 | 1.2656 | 0.2617 | 1.0000 | 4.8358 |
| peak_rss_mib | 10.5312 | 10.5312 | 7.3750 | 1.0000 | 1.4322 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 2.8711 | 2.8711 | 0.6367 | 1.0000 | 4.5092 |

## 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 101.1895 | 103.3161 | 76.6445 | 1.0078 | 1.3459 |
| reopen_ms | 0.2755 | 0.2777 | 0.5079 | 0.9982 | 0.5478 |
| hit_us | 15.3755 | 15.5210 | 7.1040 | 1.0122 | 2.1760 |
| miss_ms | 4.0603 | 0.0100 | 0.0075 | 0.0025 | 1.3587 |
| first_miss_ms | 4.3015 | 4.1994 | 0.0078 | 0.9763 | 537.2197 |
| later_miss_us | 3,969.2920 | 9.2920 | 7.3330 | 0.0024 | 1.3195 |
| update_prepare_ms | 7.1450 | 7.1474 | 0.0184 | 1.0020 | 389.6122 |
| update_durable_ms | 15.3923 | 15.1620 | 10.7937 | 0.9375 | 1.4939 |
| delete_prepare_ms | 0.0868 | 0.0887 | 0.0222 | 1.0221 | 4.3308 |
| delete_durable_ms | 10.7705 | 10.0802 | 11.1837 | 0.9942 | 0.9738 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 8.7656 | 8.7656 | 2.8750 | 1.0000 | 3.0489 |
| peak_rss_mib | 14.3281 | 14.4062 | 9.4844 | 1.0033 | 1.5165 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 30.6055 | 30.6055 | 5.9141 | 1.0000 | 5.1750 |

## 1,000,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 812.3503 | 806.2012 | 717.1937 | 1.0171 | 1.1232 |
| reopen_ms | 0.3005 | 0.2965 | 0.6675 | 0.9952 | 0.4516 |
| hit_us | 20.7705 | 20.4380 | 7.5835 | 0.9900 | 2.6951 |
| miss_ms | 45.1379 | 0.0266 | 0.0095 | 0.0006 | 2.8385 |
| first_miss_ms | 46.2590 | 44.9753 | 0.0057 | 0.9723 | 7,821.7897 |
| later_miss_us | 45,069.0840 | 17.1670 | 10.0830 | 0.0004 | 1.7026 |
| update_prepare_ms | 76.5888 | 70.3631 | 0.0233 | 0.9187 | 3,186.1567 |
| update_durable_ms | 17.4300 | 15.6807 | 11.9319 | 0.8446 | 1.3310 |
| delete_prepare_ms | 0.1210 | 0.1246 | 0.0200 | 1.0203 | 6.2313 |
| delete_durable_ms | 11.8775 | 11.8743 | 11.9497 | 0.9986 | 1.0737 |
| loaded_mib | 83.7344 | 83.7344 | 29.3867 | 1.0000 | 2.8494 |
| mutated_mib | 84.0625 | 84.0625 | 29.3867 | 1.0000 | 2.8606 |
| peak_rss_mib | 14.4375 | 14.4219 | 9.4844 | 0.9989 | 1.5189 |
| process_disk_reads_mib | 0.0039 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 219.7109 | 219.7109 | 85.3047 | 1.0000 | 2.5756 |

[Accepted observations](pair-raw.jsonl) · [Paired statistics](pair-summary.csv) · [Commands](pair-commands.jsonl) · [Environment](pair-environment.json).
