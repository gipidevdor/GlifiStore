# Checked BIGINT-pair index refinement, canonical profile

27 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these three scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

This separate profile executes one first negative query immediately after the acknowledged seed, before closing its owner. The entire subsequent reopen and mutation sequence remains verified. Values must be compared within this profile because that extra query can warm persisted pages.

## 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| canonical_miss_us | 193.5830 | 123.8750 | 16.9580 | 0.6433 | 7.3441 |
| load_ms | 12.9541 | 12.0156 | 12.2151 | 0.9320 | 0.9883 |
| reopen_ms | 0.2078 | 0.2071 | 0.4274 | 1.0070 | 0.4845 |
| hit_us | 14.5415 | 14.6250 | 5.7085 | 1.0043 | 2.5620 |
| miss_ms | 0.0017 | 0.0019 | 0.0050 | 1.1409 | 0.3800 |
| first_miss_ms | 0.0638 | 0.0828 | 0.0052 | 1.2979 | 15.7699 |
| later_miss_us | 1.4580 | 1.5420 | 4.9170 | 1.0882 | 0.3136 |
| update_prepare_ms | 1.5906 | 1.5925 | 0.0160 | 1.0152 | 101.1953 |
| update_durable_ms | 15.3448 | 15.3919 | 10.1668 | 1.0031 | 1.5139 |
| delete_prepare_ms | 1.1847 | 1.2440 | 0.0105 | 1.0298 | 118.5543 |
| delete_durable_ms | 11.7561 | 11.6596 | 11.1899 | 0.9917 | 1.0590 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5625 | 0.5000 | 0.0391 | 0.8889 | 12.8000 |
| peak_rss_mib | 8.6094 | 8.7031 | 7.0469 | 1.0109 | 1.2350 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.9258 | 0.8125 | 0.2070 | 0.8776 | 3.9245 |

## 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| canonical_miss_us | 702.3750 | 112.7920 | 16.6670 | 0.1600 | 6.6374 |
| load_ms | 23.1380 | 21.2597 | 17.4947 | 0.9177 | 1.2152 |
| reopen_ms | 0.2095 | 0.2148 | 0.4353 | 1.0220 | 0.4804 |
| hit_us | 14.9375 | 15.3330 | 6.9375 | 1.0265 | 2.1262 |
| miss_ms | 0.0018 | 0.0019 | 0.0051 | 1.0709 | 0.3765 |
| first_miss_ms | 0.5306 | 0.6000 | 0.0055 | 1.1337 | 108.7045 |
| later_miss_us | 1.5830 | 1.5840 | 5.1250 | 1.0006 | 0.3091 |
| update_prepare_ms | 11.4550 | 12.2949 | 0.0143 | 1.0585 | 838.7508 |
| update_durable_ms | 18.4612 | 17.0153 | 9.9109 | 0.8892 | 1.7168 |
| delete_prepare_ms | 7.9372 | 8.4338 | 0.0140 | 1.0676 | 605.2649 |
| delete_durable_ms | 15.7859 | 11.5695 | 11.0060 | 0.7500 | 1.0456 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 2.0625 | 1.2500 | 0.2617 | 0.6061 | 4.7761 |
| peak_rss_mib | 10.5469 | 10.5312 | 7.4375 | 1.0000 | 1.4160 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 5.5312 | 3.7969 | 0.6367 | 0.6864 | 5.9632 |

## 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| canonical_miss_us | 5,542.0830 | 142.8330 | 24.5000 | 0.0262 | 5.8299 |
| load_ms | 96.0189 | 107.4703 | 76.7419 | 1.1206 | 1.3891 |
| reopen_ms | 0.2475 | 0.2630 | 0.4875 | 1.0956 | 0.5395 |
| hit_us | 15.5420 | 15.7915 | 7.1040 | 1.0080 | 2.2229 |
| miss_ms | 0.0023 | 0.0024 | 0.0053 | 1.0266 | 0.4621 |
| first_miss_ms | 5.2755 | 5.8230 | 0.0087 | 1.0784 | 668.6906 |
| later_miss_us | 1.6250 | 1.8750 | 5.0830 | 1.1538 | 0.3689 |
| update_prepare_ms | 111.6453 | 121.8267 | 0.0200 | 1.0912 | 6,103.8483 |
| update_durable_ms | 48.1153 | 16.0326 | 11.8614 | 0.3553 | 1.3517 |
| delete_prepare_ms | 70.0334 | 78.6645 | 0.0160 | 1.1116 | 4,929.4737 |
| delete_durable_ms | 53.7522 | 13.6822 | 10.8957 | 0.2235 | 1.2053 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 17.0625 | 8.7500 | 2.8750 | 0.5128 | 3.0435 |
| peak_rss_mib | 14.3906 | 14.3750 | 9.5312 | 1.0000 | 1.5082 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 65.7695 | 41.0352 | 5.9141 | 0.6239 | 6.9386 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-canonical-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-canonical-summary.csv) · [Commands](pair-canonical-commands.jsonl) · [Environment](pair-canonical-environment.json).
