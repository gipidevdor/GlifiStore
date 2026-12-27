# Native SQL latency and process peak RSS

This compares a pre-change workspace snapshot based on `915e559` with the
borrowed SELECT and count-only catalog validation changes. Both probes used the
same source and native Release flags on macOS 27.2.1 (26B131) arm64, Apple M4,
SDK 27.2, Apple Clang 21.0.0, CMake 4.5.0 and Ninja 1.13.2. The pre-change
snapshot includes the previously developed opt-in parallel executor. Reference
and candidate SELECT probes use the ordinary serial entry configuration.
Source identity and effective configuration are recorded in the accompanying
manifests and logs. [Environment](environment.log) ·
[Reference flags](reference-flags.log) · [Candidate flags](candidate-flags.log) ·
[Reference sources](REFERENCE_SOURCE_SHA256SUMS) · [Candidate sources](SOURCE_SHA256SUMS)

## Historical benchmark

The two-campaign retention policy removes this older benchmark's output from the
current tree. The [original report and reproduction method](https://github.com/gipidevdor/GlifiStore/blob/942170a/engineering/evidence/low-rss-native-2026-11-29/README.md)
and [raw samples](https://github.com/gipidevdor/GlifiStore/blob/942170a/engineering/evidence/low-rss-native-2026-11-29/native-rss.csv)
remain in Git history. They describe the recorded source and host; they are not
current retained performance measurements. The correctness records below remain
available independently of those measurements.

## Correctness checks

- All 26 checks passed in the native Debug build with ASan and UBSan. The
  catalog and engine suites covered mixed base and delta data, NULL grouping,
  retained values, byte-limit and diagnostic parity, and the exact
  ten-million-unit aggregate budget. [ASan/UBSan](asan-tests.log)
- Five focused tests passed in the separate ThreadSanitizer configuration.
  They include the concurrent engine, admission, publication and consolidation
  witnesses. [ThreadSanitizer](tsan-tests.log)
- The installed CMake consumer and pinned clang-format checks passed.
  [Installed consumer](install-consumer.log) · [Formatting](format.log)
