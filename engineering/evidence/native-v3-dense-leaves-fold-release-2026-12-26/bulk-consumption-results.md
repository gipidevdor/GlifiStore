# Bulk staged-owner release and automatic large COW

Matched single-writer transactions on 30 nonnullable integer columns. Each source and option
has three fresh-process observations at each of 10,000, 100,000, 400,000 and 1,000,000 rows.
All cells are checked after the explicit checkpoint and reopen. The external reference uses
its existing matched durable WAL setup. The prior and candidate default, and both explicit COW
options, are measured in matched pairs. The candidate forced-ordinary control disables automatic COW.
Times and memory are medians, with acknowledgement and checkpoint shown independently.
The complete durable interval includes both operations and their intervening extent check.
RSS is the process high-water mark at the end of the timed interval, including setup; verification
and reopen occur afterward. Requested retirement remains part of the complete durable cost.

| Rows | Arm | Load (ms) | Acknowledgement (ms) | Checkpoint (ms) | Durable (ms) | Total (ms) | Reopen (ms) |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 10,000 | prior-default | 33.109 | 23.512 | 0.000 | 23.518 | 54.711 | 0.213 |
| 10,000 | candidate-default | 31.406 | 19.458 | 0.001 | 19.464 | 53.643 | 0.212 |
| 10,000 | candidate-ordinary | 32.341 | 20.651 | 0.000 | 20.660 | 52.727 | 0.211 |
| 10,000 | prior-cow | 32.887 | 21.595 | 0.000 | 21.599 | 54.495 | 0.220 |
| 10,000 | candidate-cow | 31.886 | 19.421 | 0.000 | 19.426 | 49.733 | 0.201 |
| 10,000 | reference | 30.040 | 11.125 | 5.091 | 15.794 | 45.889 | 0.492 |
| 100,000 | prior-default | 302.496 | 77.776 | 0.001 | 77.789 | 380.781 | 0.250 |
| 100,000 | candidate-default | 298.519 | 68.433 | 0.001 | 68.462 | 366.586 | 0.279 |
| 100,000 | candidate-ordinary | 288.992 | 69.942 | 0.001 | 69.970 | 357.967 | 0.294 |
| 100,000 | prior-cow | 287.005 | 79.062 | 0.001 | 79.076 | 364.373 | 0.282 |
| 100,000 | candidate-cow | 287.892 | 56.584 | 0.001 | 56.607 | 349.036 | 0.280 |
| 100,000 | reference | 332.959 | 9.658 | 26.073 | 35.397 | 368.372 | 0.570 |
| 400,000 | prior-default | 1,158.041 | 229.882 | 0.001 | 229.912 | 1,386.632 | 0.313 |
| 400,000 | candidate-default | 1,162.862 | 181.165 | 0.001 | 181.186 | 1,344.075 | 0.300 |
| 400,000 | candidate-ordinary | 1,141.578 | 213.817 | 0.001 | 213.848 | 1,358.873 | 0.322 |
| 400,000 | prior-cow | 1,152.822 | 254.888 | 0.001 | 254.919 | 1,410.382 | 0.293 |
| 400,000 | candidate-cow | 1,160.239 | 178.372 | 0.001 | 178.401 | 1,334.759 | 0.300 |
| 400,000 | reference | 1,334.437 | 10.971 | 63.628 | 73.444 | 1,406.543 | 0.659 |
| 1,000,000 | prior-default | 2,886.010 | 574.274 | 0.001 | 574.307 | 3,460.348 | 0.303 |
| 1,000,000 | candidate-default | 2,826.408 | 415.830 | 0.001 | 415.855 | 3,242.947 | 0.310 |
| 1,000,000 | candidate-ordinary | 2,813.445 | 487.011 | 0.002 | 487.043 | 3,275.993 | 0.303 |
| 1,000,000 | prior-cow | 2,874.086 | 574.318 | 0.001 | 574.353 | 3,458.818 | 0.309 |
| 1,000,000 | candidate-cow | 2,853.540 | 384.315 | 0.001 | 384.347 | 3,237.897 | 0.304 |
| 1,000,000 | reference | 3,319.680 | 10.528 | 139.434 | 150.318 | 3,470.563 | 0.565 |

| Rows | Arm | Peak RSS (MiB) | Retained WAL (bytes) | Process-attributed durable interval writes (MiB) | Main file (MiB) |
| ---: | --- | ---: | ---: | ---: | ---: |
| 10,000 | prior-default | 11.578 | 0 | 5.512 | 1.453 |
| 10,000 | candidate-default | 11.516 | 0 | 5.512 | 1.453 |
| 10,000 | candidate-ordinary | 11.562 | 0 | 5.512 | 1.453 |
| 10,000 | prior-cow | 11.609 | 0 | 4.168 | 1.453 |
| 10,000 | candidate-cow | 11.516 | 0 | 4.168 | 1.453 |
| 10,000 | reference | 8.078 | 968,232 | 1.848 | 0.918 |
| 100,000 | prior-default | 13.969 | 0 | 52.902 | 16.344 |
| 100,000 | candidate-default | 13.891 | 0 | 52.902 | 16.344 |
| 100,000 | candidate-ordinary | 14.031 | 0 | 52.902 | 16.344 |
| 100,000 | prior-cow | 14.016 | 0 | 36.645 | 16.344 |
| 100,000 | candidate-cow | 13.922 | 0 | 36.645 | 16.344 |
| 100,000 | reference | 9.344 | 11,840,912 | 14.520 | 11.227 |
| 400,000 | prior-default | 14.062 | 0 | 149.957 | 70.359 |
| 400,000 | candidate-default | 14.062 | 0 | 149.957 | 70.359 |
| 400,000 | candidate-ordinary | 14.094 | 0 | 220.312 | 70.359 |
| 400,000 | prior-cow | 14.125 | 0 | 149.957 | 70.359 |
| 400,000 | candidate-cow | 13.969 | 0 | 149.957 | 70.359 |
| 400,000 | reference | 9.641 | 50,564,792 | 56.188 | 47.941 |
| 1,000,000 | prior-default | 14.125 | 0 | 368.617 | 178.422 |
| 1,000,000 | candidate-default | 14.078 | 0 | 368.617 | 178.422 |
| 1,000,000 | candidate-ordinary | 14.062 | 0 | 547.191 | 178.422 |
| 1,000,000 | prior-cow | 14.141 | 0 | 368.617 | 178.422 |
| 1,000,000 | candidate-cow | 14.047 | 0 | 368.617 | 178.422 |
| 1,000,000 | reference | 9.734 | 128,008,432 | 123.469 | 121.367 |

| Rows | Candidate arm | Paired acknowledgement ratio | Paired durable ratio | Paired peak RSS ratio | Paired commit write ratio |
| ---: | --- | ---: | ---: | ---: | ---: |
| 10,000 | candidate-default | 0.818 | 0.818 | 0.995 | 1.000 |
| 10,000 | candidate-ordinary | 0.878 | 0.879 | 0.997 | 1.000 |
| 10,000 | candidate-cow | 0.899 | 0.899 | 0.993 | 1.000 |
| 100,000 | candidate-default | 0.880 | 0.880 | 0.996 | 1.000 |
| 100,000 | candidate-ordinary | 0.908 | 0.908 | 1.002 | 1.000 |
| 100,000 | candidate-cow | 0.716 | 0.716 | 0.994 | 1.000 |
| 400,000 | candidate-default | 0.800 | 0.800 | 1.002 | 1.000 |
| 400,000 | candidate-ordinary | 0.945 | 0.945 | 1.002 | 1.469 |
| 400,000 | candidate-cow | 0.700 | 0.700 | 0.989 | 1.000 |
| 1,000,000 | candidate-default | 0.690 | 0.690 | 1.000 | 1.000 |
| 1,000,000 | candidate-ordinary | 0.848 | 0.848 | 0.998 | 1.484 |
| 1,000,000 | candidate-cow | 0.657 | 0.657 | 0.992 | 1.000 |

Ratios are medians of repetition-matched candidate divided by prior observations.
Raw observations, exact commands, executable identities and native environment are retained.
The candidate forced ordinary is paired with the prior default. Native metadata policy and storage
bytes are qualified separately by the native fault witness. Physical media
durability qualification is independent of these local performance observations.
