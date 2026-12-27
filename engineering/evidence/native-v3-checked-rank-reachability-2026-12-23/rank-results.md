# Counted row-directory native UPDATE comparison

45 exact independently verified observations, 5 matched triplets per admitted row extent. Three nonnullable BIGINT columns. Five tombstones are established before timing. Each observation measures four point and four short-range variable-work UPDATEs on one warm owner. Each operation begins a transaction, executes its SQL, commits durably and performs an explicit checkpoint. The whole reopened relation is checked against an independent cell oracle in key windows of at most 100,000 rows outside the measured intervals. Process RSS includes the seed and timed phases; write and read bytes are attributed counters, and the main extent is a file size, not physical allocation.

Preparation and durable times are medians of the four operations in each observation. The table uses medians across the paired observations, with independent matched ratios and observed spread. The raw records retain each operation's exact timing, setup cost and process counters.

## 10,000 input rows, point

| Indicator | Unit | V3 prior | V3 counted | External reference | Counted/prior paired | Counted/reference paired |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| preparation | ms | 5.392 | 0.088 | 0.012 | 0.017 | 7.310 |
| durable_commit_checkpoint | ms | 12.195 | 10.864 | 11.968 | 0.938 | 0.908 |
| total | ms | 69.269 | 42.980 | 46.988 | 0.651 | 0.915 |
| main_growth | bytes | 393,216 | 393,216 | 0 | 1.000 | — |
| peak_rss | MiB | 9.953 | 10.031 | 7.047 | 1.008 | 1.420 |
| process_disk_writes | bytes | 2,621,440 | 606,208 | 114,688 | 0.231 | 5.286 |
| process_disk_reads | bytes | 0 | 0 | 0 | — | — |

## 10,000 input rows, range

| Indicator | Unit | V3 prior | V3 counted | External reference | Counted/prior paired | Counted/reference paired |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| preparation | ms | 7.089 | 0.190 | 0.014 | 0.027 | 13.805 |
| durable_commit_checkpoint | ms | 15.195 | 11.287 | 11.969 | 0.698 | 0.942 |
| total | ms | 89.900 | 44.942 | 47.016 | 0.504 | 0.957 |
| main_growth | bytes | 3,604,480 | 393,216 | 0 | 0.109 | — |
| peak_rss | MiB | 10.203 | 10.156 | 7.062 | 0.994 | 1.438 |
| process_disk_writes | bytes | 9,453,568 | 606,208 | 114,688 | 0.064 | 5.286 |
| process_disk_reads | bytes | 0 | 0 | 0 | — | — |

## 100,000 input rows, point

| Indicator | Unit | V3 prior | V3 counted | External reference | Counted/prior paired | Counted/reference paired |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| preparation | ms | 45.680 | 0.091 | 0.013 | 0.002 | 6.688 |
| durable_commit_checkpoint | ms | 12.940 | 11.425 | 11.976 | 0.878 | 0.952 |
| total | ms | 235.313 | 46.018 | 47.963 | 0.195 | 0.960 |
| main_growth | bytes | 393,216 | 393,216 | 0 | 1.000 | — |
| peak_rss | MiB | 14.031 | 14.109 | 8.766 | 1.004 | 1.609 |
| process_disk_writes | bytes | 22,495,232 | 622,592 | 114,688 | 0.028 | 5.429 |
| process_disk_reads | bytes | 0 | 0 | 0 | — | — |

## 100,000 input rows, range

| Indicator | Unit | V3 prior | V3 counted | External reference | Counted/prior paired | Counted/reference paired |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| preparation | ms | 64.034 | 0.174 | 0.015 | 0.003 | 11.628 |
| durable_commit_checkpoint | ms | 49.912 | 11.823 | 11.991 | 0.238 | 0.986 |
| total | ms | 450.763 | 47.870 | 48.010 | 0.106 | 0.997 |
| main_growth | bytes | 32,178,176 | 393,216 | 0 | 0.012 | — |
| peak_rss | MiB | 14.250 | 14.250 | 8.766 | 1.000 | 1.625 |
| process_disk_writes | bytes | 115,867,648 | 622,592 | 114,688 | 0.005 | 5.429 |
| process_disk_reads | bytes | 0 | 0 | 0 | — | — |

## 1,000,000 input rows, point

| Indicator | Unit | V3 prior | V3 counted | External reference | Counted/prior paired | Counted/reference paired |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| preparation | ms | 460.006 | 0.101 | 0.013 | 0.000 | 7.360 |
| durable_commit_checkpoint | ms | 15.096 | 10.979 | 11.920 | 0.751 | 0.917 |
| total | ms | 1,947.637 | 44.995 | 46.790 | 0.023 | 0.962 |
| main_growth | bytes | 458,752 | 458,752 | 0 | 1.000 | — |
| peak_rss | MiB | 14.234 | 14.281 | 9.359 | 1.003 | 1.519 |
| process_disk_writes | bytes | 220,692,480 | 737,280 | 114,688 | 0.003 | 6.429 |
| process_disk_reads | bytes | 0 | 0 | 0 | — | — |

## 1,000,000 input rows, range

| Indicator | Unit | V3 prior | V3 counted | External reference | Counted/prior paired | Counted/reference paired |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| preparation | ms | 636.942 | 0.220 | 0.018 | 0.000 | 12.678 |
| durable_commit_checkpoint | ms | 364.382 | 11.230 | 11.960 | 0.031 | 0.939 |
| total | ms | 3,986.541 | 45.922 | 48.013 | 0.012 | 0.957 |
| main_growth | bytes | 318,701,568 | 458,752 | 0 | 0.001 | — |
| peak_rss | MiB | 14.438 | 14.438 | 9.359 | 0.999 | 1.536 |
| process_disk_writes | bytes | 1,172,996,096 | 737,280 | 114,688 | 0.001 | 6.429 |
| process_disk_reads | bytes | 0 | 0 | 0 | — | — |

[Raw accepted records](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/rank-raw.jsonl) · [Complete paired statistics](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/rank-summary.csv) · [Commands](rank-commands.jsonl) · [Environment and binary digests](rank-environment.json).
