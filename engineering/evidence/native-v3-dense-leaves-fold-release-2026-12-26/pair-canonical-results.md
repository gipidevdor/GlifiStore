# Checked BIGINT-pair index refinement, canonical profile

36 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

This separate profile executes one first negative query immediately after the acknowledged seed, before closing its owner. The entire subsequent reopen and mutation sequence remains verified. Values must be compared within this profile because that extra query can warm persisted pages.

## 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| canonical_miss_us | 120.3750 | 109.6660 | 22.3750 | 0.9110 | 5.3520 |
| load_ms | 12.8614 | 12.8081 | 13.4183 | 0.9950 | 0.9556 |
| reopen_ms | 0.2090 | 0.1948 | 0.5112 | 0.9705 | 0.3812 |
| hit_us | 14.5000 | 14.7705 | 5.8750 | 1.0174 | 2.5141 |
| miss_ms | 0.0018 | 0.0019 | 0.0050 | 1.0502 | 0.3765 |
| first_miss_ms | 0.0792 | 0.0670 | 0.0054 | 0.8749 | 12.7699 |
| later_miss_us | 1.5000 | 1.4580 | 4.9160 | 0.9720 | 0.2991 |
| update_prepare_ms | 0.2143 | 0.2182 | 0.0188 | 1.0121 | 11.9718 |
| update_durable_ms | 12.7580 | 12.5513 | 9.9535 | 0.9838 | 1.1760 |
| delete_prepare_ms | 0.0952 | 0.0909 | 0.0141 | 1.0371 | 7.1703 |
| delete_durable_ms | 10.8889 | 10.1740 | 10.9973 | 0.9090 | 0.9280 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5156 | 0.5156 | 0.0391 | 1.0000 | 13.2000 |
| peak_rss_mib | 8.6406 | 8.7188 | 7.0469 | 1.0090 | 1.2395 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.7812 | 0.7812 | 0.2070 | 1.0000 | 3.7736 |

## 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| canonical_miss_us | 109.3750 | 102.1250 | 18.3340 | 0.8903 | 5.5703 |
| load_ms | 22.7530 | 21.9946 | 18.0856 | 1.0022 | 1.1455 |
| reopen_ms | 0.2005 | 0.2030 | 0.4935 | 1.0214 | 0.4123 |
| hit_us | 16.0830 | 15.7080 | 7.1255 | 0.9840 | 2.2045 |
| miss_ms | 0.0020 | 0.0021 | 0.0051 | 1.0756 | 0.4099 |
| first_miss_ms | 0.6076 | 0.4523 | 0.0054 | 0.7438 | 83.5103 |
| later_miss_us | 1.6660 | 1.6250 | 5.0420 | 0.9754 | 0.3223 |
| update_prepare_ms | 0.8431 | 0.8173 | 0.0181 | 0.9694 | 44.0054 |
| update_durable_ms | 12.4735 | 11.7111 | 10.9339 | 1.0071 | 1.0887 |
| delete_prepare_ms | 0.0905 | 0.0853 | 0.0141 | 0.9669 | 6.0384 |
| delete_durable_ms | 10.0074 | 11.0480 | 10.0526 | 1.0956 | 1.0774 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 1.2656 | 1.2656 | 0.2617 | 1.0000 | 4.8358 |
| peak_rss_mib | 10.4531 | 10.5312 | 7.4062 | 1.0090 | 1.4189 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 2.8711 | 2.8711 | 0.6367 | 1.0000 | 4.5092 |

## 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| canonical_miss_us | 144.0000 | 135.6250 | 20.7090 | 1.0032 | 6.2754 |
| load_ms | 100.5036 | 100.1997 | 77.3582 | 0.9970 | 1.2953 |
| reopen_ms | 0.2673 | 0.2718 | 0.4931 | 1.0191 | 0.5415 |
| hit_us | 15.6875 | 15.8125 | 7.0835 | 0.9947 | 2.2290 |
| miss_ms | 0.0022 | 0.0024 | 0.0055 | 1.0368 | 0.4285 |
| first_miss_ms | 5.9304 | 4.3566 | 0.0077 | 0.7346 | 567.3596 |
| later_miss_us | 1.7080 | 1.7500 | 5.4580 | 1.0252 | 0.3256 |
| update_prepare_ms | 7.4440 | 7.3867 | 0.0173 | 0.9923 | 412.9721 |
| update_durable_ms | 15.7989 | 15.7332 | 11.7345 | 0.9860 | 1.3408 |
| delete_prepare_ms | 0.0936 | 0.0917 | 0.0164 | 1.0071 | 5.7743 |
| delete_durable_ms | 10.8986 | 9.9710 | 11.9444 | 0.9158 | 0.8348 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 8.7656 | 8.7656 | 2.8750 | 1.0000 | 3.0489 |
| peak_rss_mib | 14.3281 | 14.3438 | 9.5469 | 1.0044 | 1.5025 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 30.6055 | 30.6055 | 5.9141 | 1.0000 | 5.1750 |

## 1,000,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| canonical_miss_us | 162.4170 | 150.7090 | 68.2090 | 0.9312 | 2.2095 |
| load_ms | 818.4165 | 811.2411 | 708.7503 | 0.9965 | 1.1445 |
| reopen_ms | 0.2824 | 0.2892 | 0.5800 | 1.0241 | 0.4985 |
| hit_us | 20.5210 | 20.6040 | 7.1665 | 1.0157 | 2.8750 |
| miss_ms | 0.0113 | 0.0106 | 0.0051 | 0.9337 | 2.0816 |
| first_miss_ms | 64.0699 | 47.6298 | 0.0058 | 0.7443 | 8,162.6315 |
| later_miss_us | 1.9170 | 1.7920 | 5.0410 | 0.9776 | 0.3612 |
| update_prepare_ms | 80.3835 | 79.7491 | 0.0248 | 0.9936 | 3,211.4156 |
| update_durable_ms | 16.8028 | 17.8647 | 11.4671 | 0.8963 | 1.3679 |
| delete_prepare_ms | 0.1322 | 0.1252 | 0.0210 | 0.8648 | 5.4034 |
| delete_durable_ms | 11.9610 | 10.8325 | 10.9766 | 0.9766 | 0.9869 |
| loaded_mib | 83.7344 | 83.7344 | 29.3867 | 1.0000 | 2.8494 |
| mutated_mib | 84.0625 | 84.0625 | 29.3867 | 1.0000 | 2.8606 |
| peak_rss_mib | 14.4375 | 14.3906 | 9.5469 | 0.9968 | 1.5074 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 219.7109 | 219.7109 | 85.3047 | 1.0000 | 2.5756 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-canonical-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-canonical-summary.csv) · [Commands](pair-canonical-commands.jsonl) · [Environment](pair-canonical-environment.json).
