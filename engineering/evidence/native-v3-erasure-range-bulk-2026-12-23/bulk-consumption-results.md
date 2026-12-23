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
| 10,000 | prior-default | 30.490 | 22.685 | 0.001 | 22.691 | 53.526 | 0.221 |
| 10,000 | candidate-default | 31.156 | 24.054 | 0.001 | 24.058 | 54.587 | 0.216 |
| 10,000 | candidate-ordinary | 31.275 | 21.631 | 0.000 | 21.635 | 52.616 | 0.217 |
| 10,000 | prior-cow | 31.086 | 22.613 | 0.001 | 22.618 | 53.741 | 0.207 |
| 10,000 | candidate-cow | 30.818 | 21.826 | 0.001 | 21.834 | 52.660 | 0.207 |
| 10,000 | reference | 29.770 | 10.407 | 6.045 | 16.457 | 46.227 | 0.502 |
| 100,000 | prior-default | 285.454 | 83.748 | 0.001 | 83.773 | 369.681 | 0.299 |
| 100,000 | candidate-default | 286.906 | 72.221 | 0.001 | 72.237 | 359.191 | 0.235 |
| 100,000 | candidate-ordinary | 285.936 | 87.366 | 0.001 | 87.386 | 373.336 | 0.296 |
| 100,000 | prior-cow | 283.633 | 77.548 | 0.001 | 77.567 | 361.443 | 0.256 |
| 100,000 | candidate-cow | 285.355 | 75.151 | 0.001 | 75.178 | 360.309 | 0.286 |
| 100,000 | reference | 328.250 | 8.878 | 25.107 | 34.120 | 366.177 | 0.534 |
| 400,000 | prior-default | 1,134.350 | 274.721 | 0.001 | 274.743 | 1,396.619 | 0.324 |
| 400,000 | candidate-default | 1,146.708 | 227.142 | 0.001 | 227.171 | 1,370.031 | 0.262 |
| 400,000 | candidate-ordinary | 1,142.033 | 259.473 | 0.001 | 259.507 | 1,395.389 | 0.289 |
| 400,000 | prior-cow | 1,128.716 | 245.508 | 0.001 | 245.533 | 1,380.065 | 0.297 |
| 400,000 | candidate-cow | 1,135.622 | 247.385 | 0.001 | 247.409 | 1,379.938 | 0.313 |
| 400,000 | reference | 1,326.709 | 9.474 | 63.795 | 72.312 | 1,398.027 | 0.656 |
| 1,000,000 | prior-default | 2,803.213 | 693.677 | 0.003 | 693.712 | 3,502.325 | 0.318 |
| 1,000,000 | candidate-default | 2,856.124 | 555.284 | 0.001 | 555.306 | 3,421.665 | 0.304 |
| 1,000,000 | candidate-ordinary | 2,919.035 | 654.510 | 0.002 | 654.531 | 3,553.733 | 0.296 |
| 1,000,000 | prior-cow | 2,805.688 | 559.012 | 0.001 | 559.044 | 3,364.418 | 0.328 |
| 1,000,000 | candidate-cow | 2,865.151 | 574.252 | 0.001 | 574.286 | 3,445.590 | 0.298 |
| 1,000,000 | reference | 3,329.117 | 9.538 | 135.250 | 144.821 | 3,477.656 | 0.662 |

| Rows | Arm | Peak RSS (MiB) | Retained WAL (bytes) | Process-attributed durable interval writes (MiB) | Main file (MiB) |
| ---: | --- | ---: | ---: | ---: | ---: |
| 10,000 | prior-default | 11.516 | 0 | 5.512 | 1.453 |
| 10,000 | candidate-default | 11.578 | 0 | 5.512 | 1.453 |
| 10,000 | candidate-ordinary | 11.531 | 0 | 5.512 | 1.453 |
| 10,000 | prior-cow | 11.609 | 0 | 4.168 | 1.453 |
| 10,000 | candidate-cow | 11.562 | 0 | 4.168 | 1.453 |
| 10,000 | reference | 8.078 | 968,232 | 1.848 | 0.918 |
| 100,000 | prior-default | 13.953 | 0 | 52.902 | 16.344 |
| 100,000 | candidate-default | 13.938 | 0 | 52.902 | 16.344 |
| 100,000 | candidate-ordinary | 13.953 | 0 | 52.902 | 16.344 |
| 100,000 | prior-cow | 13.875 | 0 | 36.645 | 16.344 |
| 100,000 | candidate-cow | 13.953 | 0 | 36.645 | 16.344 |
| 100,000 | reference | 9.375 | 11,840,912 | 14.520 | 11.227 |
| 400,000 | prior-default | 14.016 | 0 | 220.312 | 70.359 |
| 400,000 | candidate-default | 14.062 | 0 | 149.957 | 70.359 |
| 400,000 | candidate-ordinary | 14.094 | 0 | 220.312 | 70.359 |
| 400,000 | prior-cow | 13.953 | 0 | 149.957 | 70.359 |
| 400,000 | candidate-cow | 14.031 | 0 | 149.957 | 70.359 |
| 400,000 | reference | 9.469 | 50,564,792 | 56.188 | 47.941 |
| 1,000,000 | prior-default | 14.031 | 0 | 547.191 | 178.422 |
| 1,000,000 | candidate-default | 14.016 | 0 | 368.617 | 178.422 |
| 1,000,000 | candidate-ordinary | 14.031 | 0 | 547.191 | 178.422 |
| 1,000,000 | prior-cow | 13.922 | 0 | 368.617 | 178.422 |
| 1,000,000 | candidate-cow | 14.047 | 0 | 368.617 | 178.422 |
| 1,000,000 | reference | 9.672 | 128,008,432 | 123.469 | 121.367 |

| Rows | Candidate arm | Paired acknowledgement ratio | Paired durable ratio | Paired peak RSS ratio | Paired commit write ratio |
| ---: | --- | ---: | ---: | ---: | ---: |
| 10,000 | candidate-default | 1.083 | 1.083 | 1.007 | 1.000 |
| 10,000 | candidate-ordinary | 0.940 | 0.940 | 1.001 | 1.000 |
| 10,000 | candidate-cow | 0.965 | 0.965 | 0.995 | 1.000 |
| 100,000 | candidate-default | 0.862 | 0.862 | 0.999 | 1.000 |
| 100,000 | candidate-ordinary | 1.007 | 1.007 | 0.999 | 1.000 |
| 100,000 | candidate-cow | 0.980 | 0.980 | 1.005 | 1.000 |
| 400,000 | candidate-default | 0.831 | 0.831 | 1.001 | 0.681 |
| 400,000 | candidate-ordinary | 0.944 | 0.945 | 1.008 | 1.000 |
| 400,000 | candidate-cow | 0.998 | 0.998 | 1.008 | 1.000 |
| 1,000,000 | candidate-default | 0.798 | 0.798 | 1.002 | 0.674 |
| 1,000,000 | candidate-ordinary | 0.944 | 0.944 | 1.007 | 1.000 |
| 1,000,000 | candidate-cow | 1.027 | 1.027 | 1.009 | 1.000 |

Ratios are medians of repetition-matched candidate divided by prior observations.
Raw observations, exact commands, executable identities and native environment are retained.
The candidate forced ordinary is paired with the prior default. Native metadata policy and storage
bytes are qualified separately by the native fault witness. Physical media
durability qualification is independent of these local performance observations.
