# Bounded sanitizer fuzz profiles

The two existing repository harnesses use LLVM with ASan/UBSan and libFuzzer, the exact
repository seed/options, private copies of committed corpora and the native test owners.

| Harness | Actual runs | Reported seconds | Coverage counters | Features | Final RSS (MiB) |
| --- | ---: | ---: | ---: | ---: | ---: |
| sql_frontend | 10000 | 3 | 7082 | 15823 | 195 |
| paged_file | 594 | 21 | 20526 | 41088 | 265 |

Both harnesses exited successfully with zero failure artifacts. The paged file harness
uses its embedded ordinary, deferred prefix and installed two-BIGINT pair catalog seeds,
plus six explicit new control inputs targeting checked tuple pages. A bounded successful
campaign does not establish exhaustive coverage.
