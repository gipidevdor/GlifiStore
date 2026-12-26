# Checked BIGINT-pair index refinement, reopen profile

36 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

The original reopen profile issues no query after acknowledgement until the owner closes and reopens, with no untimed write admission before the measured UPDATE.

## 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 11.9243 | 12.9019 | 16.0274 | 1.0689 | 0.8325 |
| reopen_ms | 0.2123 | 0.2065 | 0.5145 | 1.0385 | 0.4327 |
| hit_us | 14.8125 | 14.7295 | 6.1040 | 0.9957 | 2.4130 |
| miss_ms | 0.0018 | 0.0019 | 0.0051 | 1.0342 | 0.3603 |
| first_miss_ms | 0.0753 | 0.0752 | 0.0055 | 1.0163 | 14.3333 |
| later_miss_us | 1.5000 | 1.5830 | 5.0000 | 1.0586 | 0.3025 |
| update_prepare_ms | 0.4951 | 0.2088 | 0.0181 | 0.4273 | 11.5846 |
| update_durable_ms | 15.6592 | 13.0370 | 13.2353 | 0.8995 | 0.9352 |
| delete_prepare_ms | 0.1131 | 0.1079 | 0.0138 | 0.9473 | 7.8484 |
| delete_durable_ms | 11.9321 | 11.7266 | 11.0239 | 0.9828 | 0.9766 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5156 | 0.5156 | 0.0391 | 1.0000 | 13.2000 |
| peak_rss_mib | 8.6406 | 8.6250 | 7.0625 | 1.0000 | 1.2212 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.7812 | 0.7812 | 0.2070 | 1.0000 | 3.7736 |

## 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 21.7560 | 21.8860 | 19.8381 | 1.0060 | 1.1021 |
| reopen_ms | 0.2212 | 0.2260 | 0.4443 | 0.9728 | 0.4789 |
| hit_us | 15.6250 | 15.1670 | 6.9580 | 0.9587 | 2.2195 |
| miss_ms | 0.0020 | 0.0020 | 0.0051 | 1.0629 | 0.3950 |
| first_miss_ms | 0.5911 | 0.5735 | 0.0055 | 0.9664 | 103.4825 |
| later_miss_us | 1.5830 | 1.6670 | 5.0000 | 1.0265 | 0.3416 |
| update_prepare_ms | 3.9390 | 0.8213 | 0.0153 | 0.2078 | 52.3156 |
| update_durable_ms | 15.5308 | 15.5685 | 11.1077 | 1.0040 | 1.4038 |
| delete_prepare_ms | 0.0992 | 0.1026 | 0.0206 | 1.1231 | 4.9738 |
| delete_durable_ms | 11.8830 | 11.9590 | 11.9095 | 1.0007 | 1.0042 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 1.2656 | 1.2656 | 0.2617 | 1.0000 | 4.8358 |
| peak_rss_mib | 10.5156 | 10.4688 | 7.4062 | 0.9985 | 1.4135 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 2.8711 | 2.8711 | 0.6367 | 1.0000 | 4.5092 |

## 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 126.2352 | 111.7880 | 104.6122 | 0.8584 | 1.0686 |
| reopen_ms | 0.2725 | 0.2732 | 0.4918 | 0.9690 | 0.5266 |
| hit_us | 15.6875 | 15.5210 | 7.1460 | 0.9746 | 2.1195 |
| miss_ms | 0.0030 | 0.0027 | 0.0054 | 0.9580 | 0.4943 |
| first_miss_ms | 5.6735 | 5.7815 | 0.0072 | 1.0105 | 772.3536 |
| later_miss_us | 1.7080 | 1.7920 | 5.3340 | 0.9754 | 0.3308 |
| update_prepare_ms | 40.9556 | 7.1786 | 0.0173 | 0.1736 | 416.1497 |
| update_durable_ms | 29.3263 | 17.0701 | 15.5128 | 0.6854 | 1.1569 |
| delete_prepare_ms | 0.1010 | 0.1124 | 0.0208 | 1.1617 | 5.2489 |
| delete_durable_ms | 10.8990 | 10.9800 | 14.9431 | 0.9796 | 0.7406 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 8.7656 | 8.7656 | 2.8750 | 1.0000 | 3.0489 |
| peak_rss_mib | 14.3125 | 14.3594 | 9.5312 | 1.0033 | 1.5066 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 30.6055 | 30.6055 | 5.9141 | 1.0000 | 5.1750 |

## 1,000,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 792.0725 | 803.5225 | 713.0566 | 1.0190 | 1.1192 |
| reopen_ms | 0.2916 | 0.3011 | 0.6254 | 1.1301 | 0.4814 |
| hit_us | 20.2915 | 20.1455 | 7.5835 | 1.0083 | 2.6565 |
| miss_ms | 0.0078 | 0.0079 | 0.0050 | 1.0261 | 1.5750 |
| first_miss_ms | 60.2991 | 57.4958 | 0.0057 | 0.9535 | 10,042.8592 |
| later_miss_us | 1.9590 | 1.8330 | 5.0000 | 0.9148 | 0.3696 |
| update_prepare_ms | 475.1786 | 72.7820 | 0.0217 | 0.1532 | 3,424.1723 |
| update_durable_ms | 16.9601 | 16.5064 | 11.9800 | 0.9733 | 1.3740 |
| delete_prepare_ms | 0.1238 | 0.1224 | 0.0203 | 0.9892 | 6.0432 |
| delete_durable_ms | 10.9490 | 9.9955 | 10.0140 | 0.9265 | 0.9983 |
| loaded_mib | 83.7344 | 83.7344 | 29.3867 | 1.0000 | 2.8494 |
| mutated_mib | 84.0625 | 84.0625 | 29.3867 | 1.0000 | 2.8606 |
| peak_rss_mib | 14.3438 | 14.3906 | 9.5312 | 1.0033 | 1.5082 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 219.7109 | 219.7109 | 85.3047 | 1.0000 | 2.5756 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-summary.csv) · [Commands](pair-commands.jsonl) · [Environment](pair-environment.json).
