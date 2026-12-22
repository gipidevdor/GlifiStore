# Bounded sanitizer fuzz campaign

Both existing C++23 libFuzzer harnesses built and passed with the complete native
Homebrew LLVM 23.1.7 compiler on arm64. CMake successfully linked its explicit
libFuzzer runtime probe. The fuzz preset provides ASan and UBSan, with both
configured to halt on diagnostic. The invocation records use the repository
runner's exact seed 475344, 10,000 execution limit, 4096-byte maximum input,
20-second fuzzer time limit, two-second single-input timeout, 512 MiB RSS limit,
and outer 60-second timeout. The fuzzer's internal time limit is checked between
invocations, so the file run completed in 21 elapsed fuzzer seconds.

| Harness | Executions | Fuzzer reported time | Fuzzer final reported RSS | Outcome |
|---|---:|---:|---:|---|
| `sql_frontend` | 10,000 | 3 s | 194 MiB | Exit 0 |
| `paged_file` | 1,009 | 21 s | 258 MiB | Exit 0, time-limited |

The SQL harness starts from the five repository seed files, identified by exact
SHA-256 in `cow-fuzz-seeds.txt`. The file harness starts with an empty external
corpus and its embedded ordinary-format healthy and redo seeds. During the
campaign the file harness's mutation length limit advanced to four bytes; the
harness uses these as mutation controls for constructing or mutating bounded
file pairs. Both logs contain no sanitizer diagnostic or invariant failure.
No failure artifact was generated.

Scope remains bounded parser and ordinary file-format exercise. The existing
harness does not provide direct metadata-only COW-intent fixtures, incremental
column group fixtures or group-commit concurrency schedules. Their dedicated
native fixtures, finite models, and fault tests retain their separate evidence.
The generated corpus growth is regenerable and is removed after checking the
failure artifact directories. The execution limits and successful outcomes do
not establish exhaustive input coverage.
