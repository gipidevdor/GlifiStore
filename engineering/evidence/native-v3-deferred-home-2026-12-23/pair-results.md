# Physical BIGINT-pair primary index

27 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

## 1,000 input rows

| Indicator | V3 prior | V3 pair | Reference | Pair/prior | Pair/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 12.9522 | 12.4952 | 12.7240 | 1.0831 | 1.0596 |
| reopen_ms | 0.2137 | 0.2170 | 0.4502 | 1.0150 | 0.4819 |
| hit_us | 389.0000 | 25.7080 | 5.8545 | 0.0661 | 4.3639 |
| miss_ms | 0.3908 | 0.1483 | 0.0051 | 0.3788 | 29.1249 |
| update_prepare_ms | 1.3252 | 1.6041 | 0.0155 | 1.2476 | 103.4892 |
| update_durable_ms | 15.6765 | 16.4767 | 11.0881 | 1.0303 | 1.4860 |
| delete_prepare_ms | 1.1918 | 1.2832 | 0.0112 | 1.0728 | 115.7303 |
| delete_durable_ms | 11.7893 | 11.7351 | 11.9405 | 0.9954 | 0.9798 |
| loaded_mib | 0.2031 | 0.2500 | 0.0391 | 1.2308 | 6.4000 |
| mutated_mib | 0.5000 | 0.6406 | 0.0391 | 1.2812 | 16.4000 |
| peak_rss_mib | 8.2500 | 8.3750 | 7.0469 | 1.0190 | 1.1925 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.8320 | 1.0547 | 0.2070 | 1.2676 | 5.0943 |

## 10,000 input rows

| Indicator | V3 prior | V3 pair | Reference | Pair/prior | Pair/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 20.1758 | 21.3104 | 18.8484 | 1.1035 | 1.1813 |
| reopen_ms | 0.2033 | 0.2053 | 0.4447 | 0.9878 | 0.4700 |
| hit_us | 3,806.6460 | 27.2500 | 7.1460 | 0.0071 | 3.8133 |
| miss_ms | 3.7928 | 1.2961 | 0.0052 | 0.3417 | 247.4655 |
| update_prepare_ms | 9.2498 | 11.5320 | 0.0156 | 1.2365 | 741.9894 |
| update_durable_ms | 16.8436 | 19.7426 | 11.7143 | 1.1745 | 1.7160 |
| delete_prepare_ms | 7.8205 | 7.7722 | 0.0107 | 0.9979 | 741.1184 |
| delete_durable_ms | 12.3320 | 14.9934 | 11.9944 | 1.2158 | 1.2632 |
| loaded_mib | 0.7031 | 1.0000 | 0.2617 | 1.4222 | 3.8209 |
| mutated_mib | 2.0000 | 2.8906 | 0.2617 | 1.4453 | 11.0448 |
| peak_rss_mib | 9.5625 | 10.2969 | 7.4062 | 1.0768 | 1.3903 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 5.5000 | 7.2812 | 0.6367 | 1.3239 | 11.4356 |

## 100,000 input rows

| Indicator | V3 prior | V3 pair | Reference | Pair/prior | Pair/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 87.5452 | 100.9597 | 77.7448 | 1.1532 | 1.2986 |
| reopen_ms | 0.2618 | 0.2821 | 0.4851 | 1.0775 | 0.5815 |
| hit_us | 37,069.4375 | 27.4165 | 7.0000 | 0.0007 | 3.9166 |
| miss_ms | 36.9499 | 12.6081 | 0.0056 | 0.3419 | 2,240.7658 |
| update_prepare_ms | 83.8161 | 112.5270 | 0.0203 | 1.3341 | 5,420.3627 |
| update_durable_ms | 39.4679 | 49.0360 | 11.7923 | 1.2355 | 4.1583 |
| delete_prepare_ms | 71.3714 | 70.6393 | 0.0187 | 0.9850 | 3,775.8869 |
| delete_durable_ms | 33.4564 | 44.0972 | 10.9027 | 1.3180 | 4.4317 |
| loaded_mib | 5.7969 | 8.5000 | 2.8750 | 1.4663 | 2.9565 |
| mutated_mib | 17.2812 | 25.3906 | 2.8750 | 1.4693 | 8.8315 |
| peak_rss_mib | 13.9844 | 14.1406 | 9.5000 | 1.0100 | 1.4885 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 65.2969 | 90.5195 | 5.9141 | 1.3863 | 15.3058 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/pair-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/pair-summary.csv) · [Commands](pair-commands.jsonl) · [Environment](pair-environment.json).
