# Bounded sanitizer fuzz profiles

The two existing repository harnesses use LLVM with ASan/UBSan and libFuzzer, the exact
repository seed/options, private copies of committed corpora and the native test owners.

| Harness | Actual runs | Reported seconds | Coverage counters | Features | Final RSS (MiB) |
| --- | ---: | ---: | ---: | ---: | ---: |
| sql_frontend | 10000 | 4 | 7062 | 16325 | 186 |
| paged_file | 563 | 21 | 20461 | 40670 | 288 |

Both harnesses exited successfully with zero failure artifacts. The paged file harness
uses its embedded ordinary, deferred prefix and installed two-BIGINT pair catalog seeds,
plus six retained control inputs targeting checked tuple pages. A bounded successful
campaign does not establish exhaustive coverage.
