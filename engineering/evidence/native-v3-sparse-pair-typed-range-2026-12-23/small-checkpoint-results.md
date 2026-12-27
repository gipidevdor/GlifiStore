# Automatic bounded small checkpoint prefixes

Three fresh-process repetitions of each profile and source/option. The single-writer mixed profile
alternates point UPDATE, DELETE and INSERT on distinct keys in separate transactions, with an exact
point visibility read after each acknowledgement. Both requested native placements are verified before
measurement; the external reference uses its one matched layout. Single-commit controls measure
one UPDATE and an explicit checkpoint. The two bulk controls use the exact integer fixture and
all-cell verification of the earlier staged bulk campaign. All workloads verify all rows after reopen.
The setup seed and optional consolidation are outside the measured interval.

Acknowledgement and prepared/read time are summed across the measured operations. For mixed
workloads, the combined commit/checkpoint time sums commit intervals and the final checkpoint;
for bulk it measures the whole commit-to-checkpoint interval. Total includes preparation, visibility
reads and explicit checkpoint. RSS is the process high-water mark at the end of the measured
interval (including setup). Attributed writes span the measured work, including checkpoint.

| Workload | Layout | Rows | Writes | Columns | Arm | Prepare ms | Ack ms | Ack P50 ms | Ack P99 ms | Point read ms | Checkpoint ms | Combined ms | Total ms | Reopen ms | Throughput/s |
| --- | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| mixed | delta | 10,000 | 1 | 3 | prior-default | 2.232 | 14.362 | 14.362 | 14.362 | 0.102 | 0.000 | 14.362 | 16.636 | 0.133 | 60.109 |
| mixed | delta | 10,000 | 1 | 3 | candidate-default | 2.211 | 7.199 | 7.199 | 7.199 | 0.090 | 7.780 | 14.979 | 17.281 | 0.137 | 57.868 |
| mixed | delta | 10,000 | 1 | 3 | candidate-immediate | 2.186 | 16.013 | 16.013 | 16.013 | 0.104 | 0.000 | 16.013 | 18.334 | 0.141 | 54.543 |
| mixed | delta | 10,000 | 1 | 3 | prior-explicit | 2.206 | 8.002 | 8.002 | 8.002 | 0.082 | 7.896 | 15.130 | 17.414 | 0.133 | 57.425 |
| mixed | delta | 10,000 | 1 | 3 | candidate-explicit | 2.226 | 7.217 | 7.217 | 7.217 | 0.088 | 7.796 | 15.052 | 17.353 | 0.134 | 57.627 |
| mixed | delta | 10,000 | 1 | 3 | reference | 0.017 | 7.299 | 7.299 | 7.299 | 0.019 | 4.010 | 11.310 | 11.351 | 0.410 | 88.099 |
| mixed | consolidated | 10,000 | 1 | 3 | prior-default | 2.405 | 14.962 | 14.962 | 14.962 | 0.092 | 0.000 | 14.963 | 17.471 | 0.139 | 57.237 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-default | 2.413 | 7.152 | 7.152 | 7.152 | 0.085 | 7.808 | 14.941 | 17.333 | 0.131 | 57.693 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-immediate | 2.399 | 15.639 | 15.639 | 15.639 | 0.090 | 0.000 | 15.639 | 18.135 | 0.150 | 55.142 |
| mixed | consolidated | 10,000 | 1 | 3 | prior-explicit | 2.403 | 6.975 | 6.975 | 6.975 | 0.079 | 7.836 | 14.774 | 17.307 | 0.142 | 57.780 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-explicit | 2.410 | 7.042 | 7.042 | 7.042 | 0.082 | 7.878 | 14.920 | 17.416 | 0.142 | 57.417 |
| mixed | consolidated | 10,000 | 1 | 3 | reference | 0.019 | 8.199 | 8.199 | 8.199 | 0.017 | 4.028 | 12.182 | 12.220 | 0.411 | 81.830 |
| mixed | delta | 10,000 | 24 | 3 | prior-default | 4.938 | 267.521 | 10.813 | 14.388 | 15.190 | 0.001 | 267.521 | 288.199 | 0.389 | 83.276 |
| mixed | delta | 10,000 | 24 | 3 | candidate-default | 3.902 | 131.767 | 3.873 | 15.849 | 11.073 | 7.651 | 140.377 | 155.408 | 0.195 | 154.432 |
| mixed | delta | 10,000 | 24 | 3 | candidate-immediate | 3.668 | 267.634 | 10.935 | 16.056 | 9.466 | 0.001 | 267.634 | 279.241 | 0.361 | 85.947 |
| mixed | delta | 10,000 | 24 | 3 | prior-explicit | 4.019 | 238.152 | 7.960 | 15.763 | 11.929 | 3.766 | 241.917 | 258.408 | 0.337 | 92.877 |
| mixed | delta | 10,000 | 24 | 3 | candidate-explicit | 3.848 | 136.360 | 4.166 | 16.816 | 9.728 | 6.857 | 143.217 | 160.222 | 0.618 | 149.792 |
| mixed | delta | 10,000 | 24 | 3 | reference | 0.200 | 94.479 | 3.941 | 8.009 | 0.353 | 4.132 | 98.611 | 99.191 | 0.795 | 241.957 |
| mixed | consolidated | 10,000 | 24 | 3 | prior-default | 9.521 | 268.365 | 10.784 | 15.913 | 11.157 | 0.001 | 268.366 | 289.560 | 0.260 | 82.884 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-default | 8.649 | 128.221 | 3.865 | 16.357 | 5.575 | 10.789 | 140.073 | 155.260 | 0.218 | 154.580 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-immediate | 9.583 | 272.199 | 10.833 | 15.884 | 12.215 | 0.001 | 272.200 | 293.312 | 0.637 | 81.824 |
| mixed | consolidated | 10,000 | 24 | 3 | prior-explicit | 9.724 | 230.792 | 7.839 | 18.925 | 11.421 | 3.849 | 234.640 | 257.225 | 0.547 | 93.303 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-explicit | 8.446 | 133.471 | 3.874 | 16.231 | 5.662 | 10.923 | 143.999 | 158.383 | 0.259 | 151.531 |
| mixed | consolidated | 10,000 | 24 | 3 | reference | 0.173 | 88.763 | 3.900 | 8.060 | 0.278 | 4.209 | 92.965 | 93.343 | 0.672 | 257.115 |
| mixed | delta | 100,000 | 24 | 3 | prior-default | 22.456 | 266.769 | 10.888 | 13.821 | 46.411 | 0.000 | 266.770 | 335.644 | 0.191 | 71.504 |
| mixed | delta | 100,000 | 24 | 3 | candidate-default | 22.521 | 124.966 | 3.855 | 15.595 | 44.544 | 7.828 | 132.770 | 200.003 | 0.174 | 119.998 |
| mixed | delta | 100,000 | 24 | 3 | candidate-immediate | 22.745 | 262.867 | 10.935 | 14.701 | 45.494 | 0.001 | 262.868 | 332.142 | 0.235 | 72.258 |
| mixed | delta | 100,000 | 24 | 3 | prior-explicit | 22.594 | 237.398 | 7.900 | 14.941 | 45.219 | 3.911 | 241.309 | 309.165 | 0.202 | 77.628 |
| mixed | delta | 100,000 | 24 | 3 | candidate-explicit | 22.665 | 126.602 | 3.887 | 15.679 | 45.247 | 7.821 | 133.618 | 201.277 | 0.201 | 119.239 |
| mixed | delta | 100,000 | 24 | 3 | reference | 0.152 | 94.943 | 3.967 | 8.070 | 0.212 | 4.059 | 99.002 | 99.373 | 0.514 | 241.514 |
| mixed | consolidated | 100,000 | 24 | 3 | prior-default | 66.684 | 307.819 | 10.952 | 48.770 | 46.060 | 0.001 | 307.820 | 421.000 | 0.281 | 57.007 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-default | 70.104 | 174.853 | 3.900 | 58.462 | 44.982 | 10.882 | 185.597 | 301.104 | 0.274 | 79.707 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-immediate | 69.657 | 306.276 | 10.951 | 48.554 | 47.792 | 0.001 | 306.277 | 420.731 | 0.296 | 57.044 |
| mixed | consolidated | 100,000 | 24 | 3 | prior-explicit | 68.592 | 269.851 | 8.328 | 52.113 | 44.460 | 3.053 | 272.904 | 384.704 | 0.283 | 62.386 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-explicit | 70.983 | 169.017 | 3.894 | 55.534 | 44.153 | 10.922 | 180.905 | 297.304 | 0.254 | 80.725 |
| mixed | consolidated | 100,000 | 24 | 3 | reference | 0.149 | 91.822 | 3.957 | 8.130 | 0.211 | 4.105 | 95.962 | 96.336 | 0.516 | 249.128 |
| bulk | — | 1,000 | 1 | 3 | prior-default | 1.438 | 16.474 | 16.474 | 16.474 | 0.000 | 0.000 | 16.479 | 17.922 | 0.194 | 55,795.915 |
| bulk | — | 1,000 | 1 | 3 | candidate-default | 1.424 | 9.452 | 9.452 | 9.452 | 0.000 | 7.829 | 17.285 | 18.714 | 0.194 | 53,434.979 |
| bulk | — | 1,000 | 1 | 3 | candidate-immediate | 1.367 | 17.424 | 17.424 | 17.424 | 0.000 | 0.000 | 17.428 | 18.912 | 0.186 | 52,877.180 |
| bulk | — | 1,000 | 1 | 3 | prior-explicit | 1.440 | 9.084 | 9.084 | 9.084 | 0.000 | 6.846 | 16.422 | 17.795 | 0.183 | 56,196.612 |
| bulk | — | 1,000 | 1 | 3 | candidate-explicit | 1.395 | 9.512 | 9.512 | 9.512 | 0.000 | 7.804 | 16.477 | 17.871 | 0.209 | 55,955.926 |
| bulk | — | 1,000 | 1 | 3 | reference | 0.507 | 7.611 | 7.611 | 7.611 | 0.000 | 4.042 | 11.656 | 12.168 | 0.423 | 82,184.463 |
| bulk | — | 10,000 | 1 | 30 | prior-default | 30.382 | 23.429 | 23.429 | 23.429 | 0.000 | 0.001 | 23.433 | 54.462 | 0.211 | 183,615.386 |
| bulk | — | 10,000 | 1 | 30 | candidate-default | 30.893 | 23.610 | 23.610 | 23.610 | 0.000 | 0.001 | 23.616 | 54.453 | 0.200 | 183,645.174 |
| bulk | — | 10,000 | 1 | 30 | candidate-immediate | 30.546 | 23.007 | 23.007 | 23.007 | 0.000 | 0.000 | 23.012 | 53.532 | 0.203 | 186,803.718 |
| bulk | — | 10,000 | 1 | 30 | prior-explicit | 31.470 | 20.160 | 20.160 | 20.160 | 0.000 | 4.163 | 23.953 | 55.808 | 0.198 | 179,185.513 |
| bulk | — | 10,000 | 1 | 30 | candidate-explicit | 30.933 | 18.720 | 18.720 | 18.720 | 0.000 | 4.131 | 22.855 | 53.855 | 0.198 | 185,683.781 |
| bulk | — | 10,000 | 1 | 30 | reference | 29.653 | 10.450 | 10.450 | 10.450 | 0.000 | 5.157 | 15.543 | 45.446 | 0.451 | 220,041.368 |

| Workload | Layout | Rows | Writes | Columns | Arm | Peak RSS MiB | Attributed writes MiB | WAL bytes before checkpoint | Main file MiB |
| --- | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: |
| mixed | delta | 10,000 | 1 | 3 | prior-default | 9.500 | 0.145 | 0 | 1.031 |
| mixed | delta | 10,000 | 1 | 3 | candidate-default | 9.578 | 0.156 | 32,768 | 1.031 |
| mixed | delta | 10,000 | 1 | 3 | candidate-immediate | 9.578 | 0.145 | 0 | 1.031 |
| mixed | delta | 10,000 | 1 | 3 | prior-explicit | 9.500 | 0.156 | 32,768 | 1.031 |
| mixed | delta | 10,000 | 1 | 3 | candidate-explicit | 9.547 | 0.156 | 32,768 | 1.031 |
| mixed | delta | 10,000 | 1 | 3 | reference | 6.891 | 0.027 | 4,152 | 0.133 |
| mixed | consolidated | 10,000 | 1 | 3 | prior-default | 9.812 | 0.145 | 0 | 2.000 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-default | 9.859 | 0.156 | 32,768 | 2.016 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-immediate | 9.891 | 0.145 | 0 | 2.000 |
| mixed | consolidated | 10,000 | 1 | 3 | prior-explicit | 9.844 | 0.156 | 32,768 | 2.016 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-explicit | 9.859 | 0.156 | 32,768 | 2.016 |
| mixed | consolidated | 10,000 | 1 | 3 | reference | 6.875 | 0.027 | 4,152 | 0.133 |
| mixed | delta | 10,000 | 24 | 3 | prior-default | 10.250 | 3.906 | 0 | 3.562 |
| mixed | delta | 10,000 | 24 | 3 | candidate-default | 10.281 | 3.859 | 16,384 | 3.922 |
| mixed | delta | 10,000 | 24 | 3 | candidate-immediate | 10.359 | 3.906 | 0 | 3.562 |
| mixed | delta | 10,000 | 24 | 3 | prior-explicit | 10.312 | 4.125 | 65,536 | 3.672 |
| mixed | delta | 10,000 | 24 | 3 | candidate-explicit | 10.344 | 3.859 | 16,384 | 3.922 |
| mixed | delta | 10,000 | 24 | 3 | reference | 6.906 | 0.355 | 98,912 | 0.133 |
| mixed | consolidated | 10,000 | 24 | 3 | prior-default | 10.609 | 5.984 | 0 | 5.281 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-default | 10.438 | 5.953 | 212,992 | 5.656 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-immediate | 10.578 | 5.984 | 0 | 5.281 |
| mixed | consolidated | 10,000 | 24 | 3 | prior-explicit | 10.594 | 6.203 | 65,536 | 5.422 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-explicit | 10.375 | 5.953 | 212,992 | 5.656 |
| mixed | consolidated | 10,000 | 24 | 3 | reference | 6.875 | 0.355 | 98,912 | 0.133 |
| mixed | delta | 100,000 | 24 | 3 | prior-default | 14.141 | 4.156 | 0 | 10.375 |
| mixed | delta | 100,000 | 24 | 3 | candidate-default | 14.203 | 3.984 | 32,768 | 10.734 |
| mixed | delta | 100,000 | 24 | 3 | candidate-immediate | 14.234 | 4.156 | 0 | 10.375 |
| mixed | delta | 100,000 | 24 | 3 | prior-explicit | 14.156 | 4.250 | 81,920 | 10.484 |
| mixed | delta | 100,000 | 24 | 3 | candidate-explicit | 14.281 | 3.984 | 32,768 | 10.734 |
| mixed | delta | 100,000 | 24 | 3 | reference | 8.625 | 0.359 | 107,152 | 1.480 |
| mixed | consolidated | 100,000 | 24 | 3 | prior-default | 14.469 | 31.598 | 0 | 26.438 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-default | 14.516 | 31.438 | 262,144 | 26.797 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-immediate | 14.516 | 31.598 | 0 | 26.438 |
| mixed | consolidated | 100,000 | 24 | 3 | prior-explicit | 14.531 | 31.688 | 81,920 | 26.562 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-explicit | 14.484 | 31.438 | 262,144 | 26.797 |
| mixed | consolidated | 100,000 | 24 | 3 | reference | 8.625 | 0.359 | 107,152 | 1.480 |
| bulk | — | 1,000 | 1 | 3 | prior-default | 8.000 | 0.332 | 0 | 0.312 |
| bulk | — | 1,000 | 1 | 3 | candidate-default | 7.984 | 0.332 | 81,920 | 0.312 |
| bulk | — | 1,000 | 1 | 3 | candidate-immediate | 7.984 | 0.332 | 0 | 0.312 |
| bulk | — | 1,000 | 1 | 3 | prior-explicit | 8.016 | 0.332 | 81,920 | 0.312 |
| bulk | — | 1,000 | 1 | 3 | candidate-explicit | 7.969 | 0.332 | 81,920 | 0.312 |
| bulk | — | 1,000 | 1 | 3 | reference | 6.672 | 0.055 | 24,752 | 0.023 |
| bulk | — | 10,000 | 1 | 30 | prior-default | 11.531 | 5.574 | 0 | 1.453 |
| bulk | — | 10,000 | 1 | 30 | candidate-default | 11.562 | 5.574 | 0 | 1.453 |
| bulk | — | 10,000 | 1 | 30 | candidate-immediate | 11.547 | 5.574 | 0 | 1.453 |
| bulk | — | 10,000 | 1 | 30 | prior-explicit | 11.547 | 5.574 | 1,411,248 | 1.453 |
| bulk | — | 10,000 | 1 | 30 | candidate-explicit | 11.547 | 5.574 | 1,411,248 | 1.453 |
| bulk | — | 10,000 | 1 | 30 | reference | 8.125 | 1.848 | 968,232 | 0.918 |

| Workload | Layout | Rows | Writes | Columns | Arm | Paired ack ratio | Paired combined ratio | Paired total ratio | Paired RSS ratio | Paired writes ratio |
| --- | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: | ---: |
| mixed | delta | 10,000 | 1 | 3 | candidate-default | 0.501 | 1.043 | 1.039 | 1.010 | 1.081 |
| mixed | delta | 10,000 | 1 | 3 | candidate-immediate | 1.083 | 1.083 | 1.071 | 1.007 | 1.000 |
| mixed | delta | 10,000 | 1 | 3 | candidate-explicit | 0.882 | 0.995 | 0.997 | 1.005 | 1.000 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-default | 0.476 | 0.995 | 0.992 | 1.005 | 1.081 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-immediate | 1.064 | 1.064 | 1.056 | 1.008 | 1.000 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-explicit | 1.135 | 1.064 | 1.056 | 1.002 | 1.000 |
| mixed | delta | 10,000 | 24 | 3 | candidate-default | 0.494 | 0.522 | 0.541 | 1.003 | 0.988 |
| mixed | delta | 10,000 | 24 | 3 | candidate-immediate | 1.000 | 1.000 | 0.969 | 1.011 | 1.000 |
| mixed | delta | 10,000 | 24 | 3 | candidate-explicit | 0.550 | 0.571 | 0.602 | 1.003 | 0.936 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-default | 0.478 | 0.518 | 0.533 | 0.984 | 0.995 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-immediate | 1.000 | 1.000 | 1.006 | 0.997 | 1.000 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-explicit | 0.548 | 0.579 | 0.604 | 0.985 | 0.960 |
| mixed | delta | 100,000 | 24 | 3 | candidate-default | 0.470 | 0.500 | 0.596 | 1.006 | 0.959 |
| mixed | delta | 100,000 | 24 | 3 | candidate-immediate | 0.983 | 0.983 | 0.990 | 1.007 | 1.000 |
| mixed | delta | 100,000 | 24 | 3 | candidate-explicit | 0.537 | 0.560 | 0.657 | 1.011 | 0.938 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-default | 0.555 | 0.591 | 0.702 | 1.003 | 0.995 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-immediate | 1.002 | 1.002 | 1.002 | 1.003 | 1.000 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-explicit | 0.618 | 0.650 | 0.758 | 0.997 | 0.992 |
| bulk | — | 1,000 | 1 | 3 | candidate-default | 0.584 | 1.057 | 1.050 | 0.996 | 1.000 |
| bulk | — | 1,000 | 1 | 3 | candidate-immediate | 1.055 | 1.055 | 1.052 | 0.996 | 1.000 |
| bulk | — | 1,000 | 1 | 3 | candidate-explicit | 0.997 | 1.003 | 1.004 | 0.996 | 1.000 |
| bulk | — | 10,000 | 1 | 30 | candidate-default | 0.990 | 0.990 | 1.000 | 1.003 | 1.000 |
| bulk | — | 10,000 | 1 | 30 | candidate-immediate | 0.953 | 0.953 | 0.983 | 1.001 | 1.000 |
| bulk | — | 10,000 | 1 | 30 | candidate-explicit | 0.947 | 0.954 | 0.981 | 1.000 | 1.000 |

Paired ratios are the median of repetition-matched candidate divided by prior observations.
Explicit prior and candidate arms select the existing broader deferred option; the candidate
immediate control disables automatic small selection. Both default arms use their respective
source defaults. The process-loss and native transfer witnesses are separate correctness evidence.
