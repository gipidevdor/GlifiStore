# Borrowed SQL operands and catalog extent reuse

The reference is the published `942170a` engine. The candidate adds borrowed
operands and validated catalog extent reuse to the same source tree. Both builds
use the same benchmark, native toolchain and Release flags on macOS 27.2.1 arm64
and Apple M4. The samples use five alternating pairs per workload, one fresh
process per sample. The probe checks exact typed results and checks every encoded
byte. [Environment](environment.log) · [Reference sources](REFERENCE_SOURCE_SHA256SUMS) ·
[Candidate sources](SOURCE_SHA256SUMS) · [Raw samples](native-rss.csv)

| Workload | Reference median | Candidate median | Reference peak RSS | Candidate peak RSS |
| --- | ---: | ---: | ---: | ---: |
| `TEXT` equality filter | 4.931 ms | 2.934 ms | 20.41 MiB | 20.39 MiB |
| `COUNT` over nullable `TEXT` | 1.585 ms | 0.458 ms | 20.38 MiB | 20.36 MiB |
| Encode 10,860,421 catalog bytes | 9.661 ms | 7.300 ms | 48.98 MiB | 33.47 MiB |
| Filtered numeric aggregate | 3.995 ms | 3.755 ms | 21.52 MiB | 21.53 MiB |
| Filtered page | 1.384 ms | 1.260 ms | 21.30 MiB | 21.31 MiB |
| In-memory UPDATE and commit | 0.402 ms | 0.407 ms | 14.88 MiB | 14.84 MiB |
| Global `COUNT(*)` | 9.54 µs | 10.17 µs | 21.25 MiB | 21.28 MiB |
| SELECT fixture alone | — | — | 21.16 MiB | 21.17 MiB |

Latency covers the selected operation. For SELECT this begins after parsing, and
for UPDATE it includes the public call and memory commit. The encoding timer
covers the canonical writer. Its input, independently calculated capacity hint,
and byte verification are outside timing. `/usr/bin/time -l` measures whole-process
peak RSS in bytes. The `TEXT` cases mainly reduced latency. The encoding case shows
the largest peak RSS change. Small movements in the other controls are descriptive
results for this machine and sample count.

To reproduce, build `glifistore_select_rss_benchmark` with `GLIFISTORE_BENCHMARKS=ON`
in native Release. Use the same probe against `942170a` and the candidate source.
Run `/usr/bin/time -l <probe> <workload>` in alternating reference/candidate order
for `fixture`, `count`, `aggregate`, `page`, `memory_update`, `text_filter`,
`count_text` and `encode`. See the [measurement model](../../../docs/spec/models/select-rss-benchmark.md).

## Correctness checks

The candidate test tree applies the expression and catalog changes to the
published reference. The native Debug suite passed 25 checks with ASan/UBSan.
Five focused checks passed in the separate ThreadSanitizer configuration, and
the installed package passed its standalone C++ consumer test. The witnesses
cover NULL and embedded NUL in TEXT, eager error precedence, owning results,
canonical bytes with different capacity hints, and committing the prior private
catalog after a rejected statement. The pinned formatter passed.
[ASan/UBSan](asan-tests.log) · [ThreadSanitizer](tsan-tests.log) ·
[Installed consumer](install-consumer.log) · [Formatting](format.log)
