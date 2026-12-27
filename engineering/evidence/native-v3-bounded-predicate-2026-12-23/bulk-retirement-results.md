# Bulk durable acknowledgement and explicit retirement

Matched single-writer transactions on 30 nonnullable integer columns. Each source and option
has three fresh-process observations at each of 10,000, 100,000 and 1,000,000 rows.
All cells are checked after the explicit checkpoint and reopen. The external reference uses
its existing matched durable WAL setup. The prior and candidate use identical option sets.
Times and memory are medians, with acknowledgement and checkpoint shown independently.
The complete durable interval includes both operations and their intervening extent check.
RSS is the process high-water mark at the end of the timed interval, including setup; verification
and reopen occur afterward. Requested retirement remains part of the complete durable cost.

| Rows | Arm | Load (ms) | Acknowledgement (ms) | Checkpoint (ms) | Durable (ms) | Total (ms) | Reopen (ms) |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 10,000 | prior-deferred | 30.287 | 23.303 | 0.000 | 23.311 | 53.609 | 0.203 |
| 10,000 | candidate-deferred | 30.815 | 18.901 | 3.348 | 22.195 | 52.949 | 0.195 |
| 10,000 | prior-cow-deferred | 30.267 | 22.354 | 0.000 | 22.358 | 52.787 | 0.199 |
| 10,000 | candidate-cow-deferred | 31.040 | 18.611 | 4.135 | 21.802 | 52.867 | 0.192 |
| 10,000 | reference | 29.778 | 11.288 | 5.131 | 16.454 | 46.191 | 0.468 |
| 100,000 | prior-deferred | 285.361 | 83.092 | 0.001 | 83.100 | 369.908 | 0.242 |
| 100,000 | candidate-deferred | 288.629 | 75.313 | 3.674 | 80.280 | 367.907 | 0.269 |
| 100,000 | prior-cow-deferred | 287.398 | 75.479 | 0.001 | 75.504 | 362.921 | 0.282 |
| 100,000 | candidate-cow-deferred | 290.268 | 71.767 | 4.608 | 75.594 | 365.884 | 0.275 |
| 100,000 | reference | 331.831 | 8.566 | 26.063 | 34.564 | 366.420 | 0.594 |
| 1,000,000 | prior-deferred | 2,797.560 | 620.329 | 0.001 | 620.361 | 3,410.119 | 0.328 |
| 1,000,000 | candidate-deferred | 2,852.589 | 626.249 | 7.045 | 633.318 | 3,503.573 | 0.277 |
| 1,000,000 | prior-cow-deferred | 2,812.630 | 570.377 | 0.001 | 570.401 | 3,357.290 | 0.291 |
| 1,000,000 | candidate-cow-deferred | 2,851.957 | 557.513 | 4.343 | 561.878 | 3,408.925 | 0.259 |
| 1,000,000 | reference | 3,313.643 | 8.611 | 146.113 | 154.749 | 3,468.418 | 0.653 |

| Rows | Arm | Peak RSS (MiB) | Retained WAL (bytes) | Process-attributed durable interval writes (MiB) | Main file (MiB) |
| ---: | --- | ---: | ---: | ---: | ---: |
| 10,000 | prior-deferred | 11.516 | 0 | 5.512 | 1.453 |
| 10,000 | candidate-deferred | 11.562 | 1,411,248 | 5.512 | 1.453 |
| 10,000 | prior-cow-deferred | 11.531 | 0 | 4.168 | 1.453 |
| 10,000 | candidate-cow-deferred | 11.547 | 160 | 4.168 | 1.453 |
| 10,000 | reference | 8.062 | 968,232 | 1.848 | 0.918 |
| 100,000 | prior-deferred | 13.906 | 0 | 52.902 | 16.344 |
| 100,000 | candidate-deferred | 13.938 | 17,048,072 | 52.902 | 16.344 |
| 100,000 | prior-cow-deferred | 13.906 | 0 | 36.645 | 16.344 |
| 100,000 | candidate-cow-deferred | 13.906 | 160 | 36.645 | 16.344 |
| 100,000 | reference | 9.422 | 11,840,912 | 14.520 | 11.227 |
| 1,000,000 | prior-deferred | 14.000 | 0 | 547.191 | 178.422 |
| 1,000,000 | candidate-deferred | 14.000 | 187,248,256 | 547.191 | 178.422 |
| 1,000,000 | prior-cow-deferred | 14.031 | 0 | 368.617 | 178.422 |
| 1,000,000 | candidate-cow-deferred | 13.984 | 160 | 368.617 | 178.422 |
| 1,000,000 | reference | 9.609 | 128,008,432 | 123.469 | 121.367 |

| Rows | Candidate arm | Paired acknowledgement ratio | Paired durable ratio | Paired peak RSS ratio |
| ---: | --- | ---: | ---: | ---: |
| 10,000 | candidate-deferred | 0.821 | 0.993 | 1.005 |
| 10,000 | candidate-cow-deferred | 0.840 | 0.983 | 1.001 |
| 100,000 | candidate-deferred | 0.887 | 0.945 | 1.002 |
| 100,000 | candidate-cow-deferred | 0.929 | 0.978 | 1.000 |
| 1,000,000 | candidate-deferred | 1.010 | 1.021 | 1.000 |
| 1,000,000 | candidate-cow-deferred | 1.015 | 1.023 | 0.997 |

Ratios are medians of repetition-matched candidate divided by prior observations.
Raw observations, exact commands, executable identities and native environment are retained.
This campaign covers the optional deferred profile and its COW combination. Physical media
durability qualification is independent of these local performance observations.
