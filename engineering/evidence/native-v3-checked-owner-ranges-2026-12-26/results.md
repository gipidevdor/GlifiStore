# V3 compound-key authority and mixed durable service

[Method](README.md) · [Mixed controls](mixed-results.md) · [Point controls](pair-results.md) · [Paired dataset](paired-summary.csv) · [Composite dataset](pair-summary.csv)

At one million rows the first reopened miss takes 46.259 → 44.975 ms.
After this proof, the next three negative lookups across distinct leading
keys take 45,069.084 → 17.167 µs, a 2,625× quotient of arm medians.
The reference takes 5.666 µs on its first miss and
10.083 µs on subsequent probes. The authority scan remains
the main unresolved latency cost. The earlier campaign reused one tuple.
Its timings cannot serve as the control for this cross-gap treatment.

Delta completed writes/s including checkpoint have a paired change of
+4.2% with two clients and +0.5% with eight on 10,000 rows.
Eight-client delta read P99 has a paired change of +11.4%.
Both layouts have a single durable writer. Catalog reuse removes redundant
preparation I/O while most wall time remains exposed to synchronization.
The population has just three matched repetitions per scale and layout.
The interval includes the workload's final checkpoint. Ratios divide within
pairs before taking the median. Absolute columns are independent medians.
The last column reports the observed paired range. Inspect all four profiles
and denominators when comparing process peaks, write completion and tails.

## Native composite cases

| Boundary | Prior | Candidate | SQL reference | Candidate/prior [min, max] |
| --- | ---: | ---: | ---: | ---: |
| 1,000 rows, first miss (ms) | 0.0750 | 0.0768 | 0.0053 | 0.8838 [0.8198, 1.023] |
| 1,000 rows, later miss, other gaps (µs) | 56.6670 | 1.7910 | 5.2090 | 0.02959 [0.02265, 0.0375] |
| 1,000 rows, live hit (µs) | 16.8750 | 14.6455 | 5.8330 | 0.8765 [0.7383, 1.001] |
| 1,000 rows, UPDATE preparation (ms) | 0.2438 | 0.2540 | 0.0182 | 0.8609 [0.7813, 1.068] |
| 1,000 rows, UPDATE acknowledgment (ms) | 12.4605 | 12.6397 | 10.9663 | 1.009 [0.8977, 1.03] |
| 1,000 rows, peak RSS (MiB) | 8.6875 | 8.6875 | 7.0469 | 0.9982 [0.9982, 1.007] |
| 10,000 rows, first miss (ms) | 0.4550 | 0.4435 | 0.0054 | 0.9831 [0.9745, 0.984] |
| 10,000 rows, later miss, other gaps (µs) | 400.0830 | 9.6670 | 7.3750 | 0.02414 [0.02385, 0.0242] |
| 10,000 rows, live hit (µs) | 16.6045 | 16.4790 | 6.9585 | 0.9951 [0.9799, 1.049] |
| 10,000 rows, UPDATE preparation (ms) | 0.8260 | 0.8017 | 0.0165 | 0.9655 [0.9651, 0.9802] |
| 10,000 rows, UPDATE acknowledgment (ms) | 12.5618 | 11.7395 | 9.9898 | 0.9346 [0.7072, 1.018] |
| 10,000 rows, peak RSS (MiB) | 10.5312 | 10.5312 | 7.3750 | 1 [0.9985, 1.003] |
| 100,000 rows, first miss (ms) | 4.3015 | 4.1994 | 0.0078 | 0.9763 [0.9604, 0.9783] |
| 100,000 rows, later miss, other gaps (µs) | 3,969.2920 | 9.2920 | 7.3330 | 0.002365 [0.002307, 0.002614] |
| 100,000 rows, live hit (µs) | 15.3755 | 15.5210 | 7.1040 | 1.012 [0.9751, 1.016] |
| 100,000 rows, UPDATE preparation (ms) | 7.1450 | 7.1474 | 0.0184 | 1.002 [0.9941, 1.043] |
| 100,000 rows, UPDATE acknowledgment (ms) | 15.3923 | 15.1620 | 10.7937 | 0.9375 [0.9237, 1.072] |
| 100,000 rows, peak RSS (MiB) | 14.3281 | 14.4062 | 9.4844 | 1.003 [1.002, 1.005] |
| 1,000,000 rows, first miss (ms) | 46.2590 | 44.9753 | 0.0057 | 0.9723 [0.9347, 0.9836] |
| 1,000,000 rows, later miss, other gaps (µs) | 45,069.0840 | 17.1670 | 10.0830 | 0.0003809 [0.0003183, 0.000426] |
| 1,000,000 rows, live hit (µs) | 20.7705 | 20.4380 | 7.5835 | 0.99 [0.9671, 1.035] |
| 1,000,000 rows, UPDATE preparation (ms) | 76.5888 | 70.3631 | 0.0233 | 0.9187 [0.8535, 1.068] |
| 1,000,000 rows, UPDATE acknowledgment (ms) | 17.4300 | 15.6807 | 11.9319 | 0.8446 [0.8275, 1.029] |
| 1,000,000 rows, peak RSS (MiB) | 14.4375 | 14.4219 | 9.4844 | 0.9989 [0.9935, 1.008] |

## Mixed clients

| Boundary | Prior | Candidate | SQL reference | Candidate/prior [min, max] |
| --- | ---: | ---: | ---: | ---: |
| 1,000, 2 clients, consolidated writes/s | 168.8046 | 176.2611 | 262.2982 | 1.044 [0.9678, 1.098] |
| 1,000, 2 clients, consolidated read P99 (µs) | 93.5410 | 95.5830 | 14.0000 | 1.022 [0.8288, 1.065] |
| 1,000, 2 clients, consolidated read P50 (µs) | 23.1670 | 26.6045 | 5.0840 | 1.109 [0.9234, 1.296] |
| 1,000, 2 clients, consolidated write P95 (ms) | 15.9328 | 15.9717 | 4.0331 | 0.9993 [0.9429, 1.063] |
| 1,000, 2 clients, consolidated peak RSS (MiB) | 9.2344 | 9.1719 | 6.8594 | 0.9932 [0.9814, 1.019] |
| 1,000, 2 clients, delta writes/s | 168.7983 | 170.1237 | 262.2982 | 1.016 [0.9377, 1.077] |
| 1,000, 2 clients, delta read P99 (µs) | 58.7090 | 52.2080 | 14.0000 | 0.8893 [0.5163, 1.055] |
| 1,000, 2 clients, delta read P50 (µs) | 13.2920 | 13.3750 | 5.0840 | 0.9497 [0.9483, 1.041] |
| 1,000, 2 clients, delta write P95 (ms) | 15.9968 | 16.0106 | 4.0331 | 0.9972 [0.9452, 1.001] |
| 1,000, 2 clients, delta peak RSS (MiB) | 8.8750 | 8.8594 | 6.8594 | 0.9982 [0.993, 1] |
| 10,000, 2 clients, consolidated writes/s | 169.7563 | 169.6896 | 248.3890 | 0.9996 [0.9047, 1.027] |
| 10,000, 2 clients, consolidated read P50 (µs) | 30.1250 | 24.6460 | 4.6670 | 0.8686 [0.8164, 1.033] |
| 10,000, 2 clients, consolidated write P95 (ms) | 16.0048 | 15.9347 | 4.0248 | 0.9936 [0.9437, 1.063] |
| 10,000, 2 clients, consolidated peak RSS (MiB) | 10.3906 | 10.4062 | 7.0156 | 1.006 [1, 1.023] |
| 10,000, 2 clients, delta writes/s | 171.4296 | 183.5067 | 248.3890 | 1.042 [0.9964, 1.128] |
| 10,000, 2 clients, delta read P50 (µs) | 14.6045 | 16.2500 | 4.6670 | 0.9836 [0.8615, 1.183] |
| 10,000, 2 clients, delta write P95 (ms) | 16.0128 | 14.9766 | 4.0248 | 1.001 [0.8714, 1.061] |
| 10,000, 2 clients, delta peak RSS (MiB) | 9.9219 | 9.8906 | 7.0156 | 1.006 [0.9859, 1.006] |
| 10,000, 4 clients, consolidated writes/s | 165.2903 | 169.7324 | 252.8925 | 1.027 [1.01, 1.043] |
| 10,000, 4 clients, consolidated read P50 (µs) | 30.7080 | 26.1245 | 8.0000 | 0.854 [0.8507, 1.025] |
| 10,000, 4 clients, consolidated write P95 (ms) | 16.8290 | 16.8984 | 4.0563 | 1.004 [0.9959, 1.004] |
| 10,000, 4 clients, consolidated peak RSS (MiB) | 10.7500 | 10.8125 | 7.2656 | 1.007 [0.9985, 1.015] |
| 10,000, 4 clients, delta writes/s | 177.0929 | 166.4482 | 252.8925 | 0.949 [0.8989, 0.9615] |
| 10,000, 4 clients, delta read P50 (µs) | 13.5210 | 18.7500 | 8.0000 | 1.356 [1.023, 1.393] |
| 10,000, 4 clients, delta write P95 (ms) | 16.0273 | 16.0356 | 4.0563 | 1.001 [1, 1.069] |
| 10,000, 4 clients, delta peak RSS (MiB) | 10.1406 | 10.1562 | 7.2656 | 0.9969 [0.9954, 1.008] |
| 10,000, 8 clients, consolidated writes/s | 177.2896 | 178.4484 | 264.6993 | 0.9867 [0.9677, 1.007] |
| 10,000, 8 clients, consolidated read P99 (µs) | 265.9580 | 263.1250 | 172.6670 | 1.058 [0.9757, 1.166] |
| 10,000, 8 clients, consolidated read P50 (µs) | 30.4790 | 30.0625 | 11.1880 | 0.9691 [0.8954, 1.072] |
| 10,000, 8 clients, consolidated write P95 (ms) | 15.0977 | 16.0265 | 4.0232 | 0.9938 [0.9467, 1.079] |
| 10,000, 8 clients, consolidated peak RSS (MiB) | 11.8906 | 11.9844 | 7.7656 | 0.9987 [0.9961, 1.014] |
| 10,000, 8 clients, delta writes/s | 171.4502 | 172.3409 | 264.6993 | 1.005 [0.98, 1.108] |
| 10,000, 8 clients, delta read P99 (µs) | 219.3750 | 245.6250 | 172.6670 | 1.114 [1.06, 1.158] |
| 10,000, 8 clients, delta read P50 (µs) | 22.2710 | 25.2295 | 11.1880 | 1.133 [1.11, 1.134] |
| 10,000, 8 clients, delta write P95 (ms) | 16.1089 | 15.9081 | 4.0232 | 0.9846 [0.9424, 1.001] |
| 10,000, 8 clients, delta peak RSS (MiB) | 10.9062 | 10.9062 | 7.7656 | 1.001 [0.9914, 1.013] |
