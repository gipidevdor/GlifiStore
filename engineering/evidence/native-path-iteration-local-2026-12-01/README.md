# Second native optimization pass

The Release comparisons used native Apple M4 arm64, macOS 27.2.1 (26B131),
SDK 27.2 and Apple Clang 21.0.0 with C++23, `-O3` and `-DNDEBUG`.
Each control is the exact preceding optimized source for its measured
module. The checkout already included the first path optimization pass,
whose accepted source is recorded separately. Reverse patches reproduce
the relevant control modules in disposable copies. [Candidate source](SOURCE_SHA256SUMS)
[Previous campaign](../native-path-optimization-local-2026-12-01/README.md)

## Measured paths

| Workload | Preceding source | Candidate |
| --- | ---: | ---: |
| Unfiltered large OFFSET, 100,000 rows | 396.92 µs | 1.22 µs |
| Known-empty BIGINT comparison with NULL, 100,000 rows | 49.15 µs | 1.01 µs |
| Mixed-scale DECIMAL predicate | 10.03 ms | 9.57 ms |
| Dense BIGINT catalog decode, 60,001 rows and 8 columns | 4.963 ms | 1.876 ms |
| Count-only encoded extent of the same catalog | 433.11 µs | 0.625 µs |

The SQL cases use nine alternating process pairs, with 50 queries in each
process measurement. Exact rows, bounds and digests agreed. The zero-offset
control had a paired time ratio of 0.9975. The known-empty route retains the
original logical predicate charge. [Observations](execution/select-prefix-paired.csv)
[Summary](execution/select-prefix-summary.txt) [Reproduction](execution/select-prefix-reproduction.txt)

Nine alternating Release process pairs cover dense catalog count, encode
and decode, together with a small and a nullable control. Four fixture
payloads agreed byte for byte and decoded cells matched their oracle.
[Observations](storage/dense-catalog-paired.csv) [Summary](storage/dense-catalog-summary.csv)
[Reproduction](storage/reproduction.txt)

Thirteen frontend process pairs give median candidate/baseline ratios
of 0.897 for positional INSERT, 0.934 for simple SELECT and 0.911 for typed
literals. Quoted controls remain within 0.6% of baseline. A differential
witness compared 14,966 AST, value and diagnostic records byte for byte.
[Observations](frontend/prefix-paired.csv) [Summary](frontend/summary.txt)
[Reproduction](frontend/reproduction.txt)

The named-zone adapter floors the civil coordinate once before looking up
whole-second candidates. Eleven process pairs on the native 2026f rules
matched coordinate digests, conversion round trips and gap and overlap
rejection. The measured paired ratios were 0.988 for UTC, 0.969 for
Monrovia and 0.983 for Rome. [Observations](named-zone-paired.csv)
[Summary](named-zone-summary.txt) [Reproduction](named-zone-reproduction.txt)

## Integrated verification

The native `scripts/dev.sh verify` profile passed [64 ASan/UBSan tests](asan-ubsan.log)
and the [installed consumer](installed-consumer.log).
The `scripts/dev.sh races` profile passed [11 ThreadSanitizer tests](tsan.log).
Formatting used clang-format 21.1.8.
