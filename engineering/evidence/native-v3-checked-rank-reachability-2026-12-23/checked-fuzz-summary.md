# Bounded sanitizer fuzz profiles

The two existing repository harnesses use LLVM with ASan/UBSan and libFuzzer, the exact
repository seed/options, private copies of committed corpora and the native test owners.

| Harness | Actual runs | Reported seconds | Coverage counters | Features | Final RSS (MiB) |
| --- | ---: | ---: | ---: | ---: | ---: |
| sql_frontend | 10000 | 3 | 7070 | 15977 | 192 |
| paged_file | 906 | 21 | 16608 | 31431 | 271 |

Both harnesses exited successfully with zero failure artifacts. The paged file harness
uses its existing embedded catalog and ordinary redo seeds. A bounded successful campaign
does not establish exhaustive coverage, and the supplemental mode-specific harness has
its own explicit fixture and recorded controls.
