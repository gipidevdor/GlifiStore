# Checked BIGINT-pair index refinement, reopen profile

36 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

The original reopen profile issues no query after acknowledgement until the owner closes and reopens, with no untimed write admission before the measured UPDATE.

## 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 13.1509 | 13.8358 | 13.2705 | 0.9994 | 1.0296 |
| reopen_ms | 0.2327 | 0.2352 | 0.5940 | 1.0109 | 0.4077 |
| hit_us | 16.8540 | 16.8540 | 6.7495 | 0.9975 | 2.5440 |
| miss_ms | 0.0021 | 0.0022 | 0.0059 | 1.0070 | 0.3768 |
| first_miss_ms | 0.0777 | 0.0785 | 0.0061 | 1.0102 | 12.6450 |
| later_miss_us | 1.7080 | 1.8330 | 5.7500 | 1.0246 | 0.3188 |
| update_prepare_ms | 0.2479 | 0.2514 | 0.0200 | 1.0141 | 12.5687 |
| update_durable_ms | 10.9399 | 14.6253 | 10.9174 | 0.9461 | 1.2497 |
| delete_prepare_ms | 0.1267 | 0.1314 | 0.0154 | 1.0372 | 9.4005 |
| delete_durable_ms | 10.8798 | 9.8925 | 10.9724 | 0.9169 | 0.9077 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5156 | 0.5156 | 0.0391 | 1.0000 | 13.2000 |
| peak_rss_mib | 8.6875 | 8.6406 | 7.0469 | 0.9946 | 1.2239 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.7812 | 0.7812 | 0.2070 | 1.0000 | 3.7736 |

## 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 21.8201 | 21.7312 | 18.1734 | 1.0032 | 1.2045 |
| reopen_ms | 0.1965 | 0.2051 | 0.5425 | 1.0017 | 0.3780 |
| hit_us | 16.3960 | 15.6040 | 7.0625 | 0.9609 | 2.2144 |
| miss_ms | 0.0021 | 0.0020 | 0.0050 | 1.0150 | 0.4018 |
| first_miss_ms | 0.4537 | 0.4430 | 0.0055 | 0.9765 | 79.3480 |
| later_miss_us | 1.5840 | 1.5840 | 5.0000 | 1.0000 | 0.3249 |
| update_prepare_ms | 0.8238 | 0.8383 | 0.0157 | 1.0176 | 53.7139 |
| update_durable_ms | 10.8298 | 11.7672 | 11.1445 | 1.0817 | 1.0846 |
| delete_prepare_ms | 0.0937 | 0.1003 | 0.0189 | 1.0925 | 5.3016 |
| delete_durable_ms | 10.9212 | 10.9507 | 11.0348 | 0.9326 | 0.9286 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 1.2656 | 1.2656 | 0.2617 | 1.0000 | 4.8358 |
| peak_rss_mib | 10.5156 | 10.5000 | 7.4219 | 0.9985 | 1.4147 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 2.8711 | 2.8711 | 0.6367 | 1.0000 | 4.5092 |

## 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 103.0863 | 100.7228 | 77.2955 | 0.9806 | 1.3161 |
| reopen_ms | 0.2868 | 0.2745 | 0.4717 | 0.9815 | 0.5873 |
| hit_us | 15.6875 | 15.2505 | 7.0000 | 0.9721 | 2.1607 |
| miss_ms | 0.0024 | 0.0027 | 0.0051 | 0.9476 | 0.5387 |
| first_miss_ms | 4.3674 | 4.3363 | 0.0080 | 0.9956 | 532.4936 |
| later_miss_us | 1.9160 | 1.6660 | 4.9590 | 0.8695 | 0.3360 |
| update_prepare_ms | 7.3649 | 7.3820 | 0.0195 | 1.0013 | 380.1412 |
| update_durable_ms | 15.3152 | 15.8032 | 10.9951 | 1.0009 | 1.4427 |
| delete_prepare_ms | 0.0929 | 0.0917 | 0.0230 | 0.9770 | 4.1049 |
| delete_durable_ms | 10.0469 | 9.8885 | 9.9793 | 0.8933 | 0.9078 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 8.7656 | 8.7656 | 2.8750 | 1.0000 | 3.0489 |
| peak_rss_mib | 14.3125 | 14.3594 | 9.4688 | 1.0033 | 1.5173 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 30.6055 | 30.6055 | 5.9141 | 1.0000 | 5.1750 |

## 1,000,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 812.8162 | 799.6320 | 720.5983 | 0.9769 | 1.1024 |
| reopen_ms | 0.2935 | 0.2928 | 0.6505 | 0.9922 | 0.4501 |
| hit_us | 20.8955 | 19.6250 | 7.8750 | 0.9411 | 2.4921 |
| miss_ms | 0.0109 | 0.0101 | 0.0050 | 0.8740 | 2.0422 |
| first_miss_ms | 46.7760 | 46.6217 | 0.0057 | 0.9967 | 8,226.8691 |
| later_miss_us | 2.0000 | 1.9580 | 4.9580 | 0.9165 | 0.3949 |
| update_prepare_ms | 78.6510 | 77.0220 | 0.0248 | 0.9800 | 3,136.8726 |
| update_durable_ms | 16.8096 | 15.9036 | 11.8745 | 0.9413 | 1.3325 |
| delete_prepare_ms | 0.1240 | 0.1306 | 0.0235 | 1.0527 | 5.7234 |
| delete_durable_ms | 10.8760 | 10.9320 | 10.0343 | 1.0801 | 1.0872 |
| loaded_mib | 83.7344 | 83.7344 | 29.3867 | 1.0000 | 2.8494 |
| mutated_mib | 84.0625 | 84.0625 | 29.3867 | 1.0000 | 2.8606 |
| peak_rss_mib | 14.4062 | 14.3750 | 9.4844 | 0.9989 | 1.5157 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 219.7109 | 219.7109 | 85.3047 | 1.0000 | 2.5756 |

[Accepted observations](pair-raw.jsonl) · [Paired statistics](pair-summary.csv) · [Commands](pair-commands.jsonl) · [Environment](pair-environment.json).
