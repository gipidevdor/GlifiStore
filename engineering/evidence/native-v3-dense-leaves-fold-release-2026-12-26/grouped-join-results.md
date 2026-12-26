# Direct terminal grouped JOIN

Four alternating prior/candidate pairs per layout at each of 1,000, 10,000 and
100,000 rows. The native Release analytical workload is unchanged. Every
process verifies its complete analytical result oracle, including each of the
eight direct JOIN groups in every measured call. The other four measured
queries retain their own ordinary result oracles and timing populations.

Each process contributes the median of 20, 8 or 3 query calls respectively.
The paired ratio is the median of candidate/prior within the four paired
processes, with the full observed range supplied separately. The ordinal and
group charges still precede every result demand. The retained representative
and checked SUM proof remove the member coordinate stream for the admitted
terminal shape. Typed source preparation, source scratch and the ordinary
signed matcher remain within their original boundaries.

| Rows | Layout | Calls per process | Prior grouped JOIN (ms) | Candidate (ms) | Paired ratio [min, max] | Prior / candidate process peak RSS (MiB) | Prior / candidate process attributed writes (MiB) |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 1,000 | delta | 20 | 0.127094 | 0.123542 | 0.9781 [0.9477, 1.2446] | 9.883 / 9.734 | 0.000 / 0.000 |
| 1,000 | consolidated | 20 | 0.161209 | 0.157219 | 0.9749 [0.9662, 0.9881] | 10.070 / 10.062 | 0.000 / 0.000 |
| 10,000 | delta | 8 | 2.662917 | 2.168906 | 0.8166 [0.8119, 0.8198] | 11.797 / 11.695 | 2.000 / 1.844 |
| 10,000 | consolidated | 8 | 2.835354 | 2.371844 | 0.8439 [0.8271, 0.8494] | 12.078 / 12.094 | 2.000 / 1.844 |
| 100,000 | delta | 3 | 21.159417 | 18.230250 | 0.8818 [0.8004, 0.9177] | 37.578 / 37.422 | 9.035 / 6.902 |
| 100,000 | consolidated | 3 | 23.338708 | 20.726271 | 0.8842 [0.8065, 0.9479] | 37.812 / 37.766 | 9.035 / 6.902 |

Peak RSS, CPU and attributed I/O apply to the complete process, including
setup, the separate consolidation when selected and all five query families.
The grouped JOIN interval begins with the query demand and finishes when its
owned result is returned. The full paired CSV preserves the other query
medians, latency extrema, attributed disk transfers and peak RSS. The original
shape limits, exact work checks and first overflow remain separate obligations.

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/grouped-join-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/grouped-join-summary.csv) · [Exact commands](grouped-join-commands.jsonl) · [Environment and binary identity](grouped-join-environment.json) · [Runner](grouped-join-campaign.py).
