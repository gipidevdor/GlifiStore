# Checked BIGINT-pair index refinement, reopen profile

36 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

The original reopen profile issues no query after acknowledgement until the owner closes and reopens, with no untimed write admission before the measured UPDATE.

## 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 14.1351 | 12.9648 | 13.6306 | 0.9386 | 0.9457 |
| reopen_ms | 0.2378 | 0.2327 | 0.5804 | 0.8938 | 0.3952 |
| hit_us | 16.7085 | 16.7705 | 6.7500 | 1.0000 | 2.4907 |
| miss_ms | 0.0022 | 0.0021 | 0.0057 | 0.9251 | 0.3680 |
| first_miss_ms | 0.0913 | 0.0736 | 0.0061 | 0.8334 | 11.8578 |
| later_miss_us | 1.7500 | 1.7080 | 5.6670 | 0.9195 | 0.2979 |
| update_prepare_ms | 0.2512 | 0.2501 | 0.0189 | 0.9954 | 13.3930 |
| update_durable_ms | 11.7475 | 12.6533 | 11.8885 | 1.0771 | 1.0643 |
| delete_prepare_ms | 0.1180 | 0.0927 | 0.0216 | 0.7850 | 5.2585 |
| delete_durable_ms | 10.9116 | 9.9913 | 10.9712 | 0.9157 | 0.9042 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5156 | 0.5156 | 0.0391 | 1.0000 | 13.2000 |
| peak_rss_mib | 8.6719 | 8.7188 | 7.0781 | 1.0054 | 1.2318 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.7812 | 0.7812 | 0.2070 | 1.0000 | 3.7736 |

## 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 22.1075 | 21.8529 | 18.0788 | 1.0007 | 1.1629 |
| reopen_ms | 0.2045 | 0.2000 | 0.5002 | 0.9965 | 0.4210 |
| hit_us | 15.8960 | 16.2910 | 6.7920 | 1.0393 | 2.3986 |
| miss_ms | 0.0021 | 0.0020 | 0.0050 | 0.9796 | 0.4093 |
| first_miss_ms | 0.5878 | 0.4538 | 0.0054 | 0.7532 | 83.7951 |
| later_miss_us | 1.6670 | 1.7080 | 4.9160 | 1.0006 | 0.3445 |
| update_prepare_ms | 0.8250 | 0.8267 | 0.0152 | 1.0021 | 54.9071 |
| update_durable_ms | 15.4113 | 11.7370 | 11.0062 | 0.7610 | 1.0656 |
| delete_prepare_ms | 0.0849 | 0.0960 | 0.0163 | 1.0186 | 4.9103 |
| delete_durable_ms | 8.9072 | 10.8956 | 9.9972 | 1.2232 | 1.0899 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 1.2656 | 1.2656 | 0.2617 | 1.0000 | 4.8358 |
| peak_rss_mib | 10.4531 | 10.5156 | 7.4062 | 1.0075 | 1.4198 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 2.8711 | 2.8711 | 0.6367 | 1.0000 | 4.5092 |

## 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 101.9731 | 101.3017 | 75.9950 | 0.9686 | 1.3119 |
| reopen_ms | 0.2824 | 0.2861 | 0.4840 | 1.0239 | 0.5652 |
| hit_us | 16.0625 | 15.8125 | 7.4370 | 0.9844 | 2.0902 |
| miss_ms | 0.0025 | 0.0025 | 0.0051 | 1.0085 | 0.4798 |
| first_miss_ms | 5.9363 | 4.3455 | 0.0085 | 0.7286 | 514.6618 |
| later_miss_us | 1.7910 | 1.6250 | 5.0000 | 0.9073 | 0.3277 |
| update_prepare_ms | 7.4577 | 7.3416 | 0.0175 | 0.9836 | 417.6742 |
| update_durable_ms | 14.1234 | 16.0197 | 10.8546 | 1.1164 | 1.4758 |
| delete_prepare_ms | 0.0994 | 0.0922 | 0.0159 | 0.9279 | 5.5065 |
| delete_durable_ms | 9.9492 | 8.9978 | 11.8948 | 0.9044 | 0.8056 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 8.7656 | 8.7656 | 2.8750 | 1.0000 | 3.0489 |
| peak_rss_mib | 14.3438 | 14.3281 | 9.5156 | 1.0000 | 1.5041 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 30.6055 | 30.6055 | 5.9141 | 1.0000 | 5.1750 |

## 1,000,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 818.0430 | 804.6628 | 711.9226 | 0.9835 | 1.1316 |
| reopen_ms | 0.3091 | 0.2999 | 0.6685 | 0.9724 | 0.4547 |
| hit_us | 21.1045 | 20.6870 | 8.0625 | 0.9802 | 2.5762 |
| miss_ms | 0.0112 | 0.0108 | 0.0051 | 0.9627 | 2.0924 |
| first_miss_ms | 63.6267 | 47.6879 | 0.0057 | 0.7507 | 8,306.8550 |
| later_miss_us | 2.0000 | 1.8340 | 5.0000 | 0.9781 | 0.3666 |
| update_prepare_ms | 80.5403 | 79.8038 | 0.0256 | 0.9927 | 3,119.4071 |
| update_durable_ms | 14.9229 | 16.8468 | 11.9349 | 1.1248 | 1.5517 |
| delete_prepare_ms | 0.1233 | 0.1186 | 0.0205 | 0.9473 | 5.8086 |
| delete_durable_ms | 11.8910 | 10.8985 | 11.9392 | 0.9165 | 0.9845 |
| loaded_mib | 83.7344 | 83.7344 | 29.3867 | 1.0000 | 2.8494 |
| mutated_mib | 84.0625 | 84.0625 | 29.3867 | 1.0000 | 2.8606 |
| peak_rss_mib | 14.4219 | 14.4062 | 9.5312 | 0.9989 | 1.5131 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 219.7109 | 219.7109 | 85.3047 | 1.0000 | 2.5756 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-summary.csv) · [Commands](pair-commands.jsonl) · [Environment](pair-environment.json).
