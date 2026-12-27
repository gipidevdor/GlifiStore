# Native disordered composite keys and wide key declarations

GFS-EVID-NATIVE-KEY-PERMUTATION-20261206 compares the exact preceding
working source with the candidate on Apple M4 arm64.

- A checked disordered delta can keep one immutable vector of 32-bit
  encounter ordinals. Point operations search in key order and return the
  actual encounter ordinal. Deletion retains the same large vector with
  the bounded mask already used by unary keys. Private mutation stages
  both byte extent and successor metadata before publishing them.
- Disordered appends sort the incoming ordinals when needed, find merge
  positions by exponential and binary search, and copy known old spans.
  Strict appends to ordered owners keep their tail-only check.
- The online constraint validator can insert in the checked interval
  adjacent to its last accepted tree node. Catalog validation matches the
  exact ordinal sequence before retaining an existing permutation.
- Wide CREATE binds primary-key names through contiguous 16-bit ordering.
  A bounded prefix preserves early duplicate rejection.

## Public SQL paths

The fixture inserts 8,192 rows, warms one append and measures five
96-row appends. Point operations each include 17 exact hits and 17
misses. A disordered fixture inserts its prefill batches in reversed
order and preserves their within-batch order. Both binaries check the
same typed cells, row counts, effects and final state. The two-key unary
BOOLEAN case supplies a small control. RSS is the process peak.

| Disordered composite case | Operation | Unit | Prior | Candidate |
| --- | --- | --- | ---: | ---: |
| BIGINT | Append 96 rows | µs | 5,237.042 | 6.042 |
| BIGINT | Point SELECT | µs | 68.166 | 0.833 |
| BIGINT | Point UPDATE | µs | 6,568.104 | 1.729 |
| BIGINT | Point DELETE | µs | 3,806.021 | 2.042 |
| BIGINT | Peak RSS | MiB | 8.297 | 7.812 |
| TEXT | Append 96 rows | µs | 8,621.833 | 25.084 |
| TEXT | Point SELECT | µs | 813.333 | 1.062 |
| TEXT | Point UPDATE | µs | 9,707.520 | 2.812 |
| TEXT | Point DELETE | µs | 5,354.125 | 3.000 |
| TEXT | Peak RSS | MiB | 9.906 | 8.703 |
| DECIMAL | Append 96 rows | µs | 7,066.958 | 25.708 |
| DECIMAL | Point SELECT | µs | 795.021 | 0.875 |
| DECIMAL | Point UPDATE | µs | 8,018.916 | 2.542 |
| DECIMAL | Point DELETE | µs | 4,581.208 | 2.063 |
| DECIMAL | Peak RSS | MiB | 9.922 | 8.688 |

Ratios summarize per-type median paired values, with the candidate as
numerator. The full summary preserves each domain and operation.

| Case | Append | Point SELECT | Point UPDATE | Point DELETE | Peak RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| Disordered composite across all twelve scalar types | 0.00371 | 0.00111 | 0.000325 | 0.000477 | 0.876 |
| Ordered composite controls | 0.988 | 0.934 | 1.07 | 1.02 | 1 |
| Wide unary controls | 0.984 | 1 | 1.24 | 1.01 | 1 |
| Two-key unary BOOLEAN control | 0.985 | 1.04 | 1 | 1.02 | 0.997 |

## Catalog codec and parser

Both codec binaries use the same canonical 32,768-row payload and check
exact output bytes or every decoded cell outside the timed interval.
First decode measures the application codec after loading the bytes.
It captures initial validation and permutation construction. The wide
DDL fixture checks bind order and the exact duplicate diagnostic.

| Focused control | Unit | Prior | Candidate |
| --- | --- | ---: | ---: |
| Ordered BIGINT first decode | ms | 0.641 | 0.571 |
| Ordered BIGINT first decode peak RSS | MiB | 6.953 | 6.953 |
| Reversed BIGINT runs first decode | ms | 11.275 | 3.495 |
| Reversed BIGINT runs first decode peak RSS | MiB | 7.984 | 8.109 |
| Random BIGINT first decode | ms | 15.445 | 16.542 |
| Random BIGINT first decode peak RSS | MiB | 7.984 | 8.109 |
| Ordered TEXT/DECIMAL first decode | ms | 3.272 | 3.246 |
| Ordered TEXT/DECIMAL first decode peak RSS | MiB | 11.797 | 11.781 |
| Reversed TEXT/DECIMAL runs first decode | ms | 21.988 | 7.373 |
| Reversed TEXT/DECIMAL runs first decode peak RSS | MiB | 12.812 | 12.938 |
| Random TEXT/DECIMAL first decode | ms | 27.306 | 29.411 |
| Random TEXT/DECIMAL first decode peak RSS | MiB | 12.812 | 12.953 |
| Dense 10,000-member DDL | ms | 5.102 | 2.358 |
| Permuted 10,000-member DDL | ms | 4.412 | 3.820 |
| Late duplicate DDL | ms | 3.006 | 2.550 |
| Early duplicate DDL | ms | 1.048 | 1.070 |
| Three-member key in 10,000-column DDL | ms | 0.679 | 0.676 |
| Dense wide DDL peak RSS | MiB | 9.734 | 9.031 |

The indexed SQL point route covers direct tuple equality within the
inline degree. It charges the ordinary predicate work at the hit or
miss. Other shapes use ordinary SQL execution. Each new append
permutation emits its compact ordinal extent. Benchmarks above use the
in-memory transaction path and the application codec separately; the raw
files retain encode, warm decoder and full process peak measurements.

## Reproduction

Export `7e32b54bc63594e65008616d718f71e152fbe53c` into separate source
trees. Apply the preceding campaign's `composite-candidate.patch` to
both trees and verify that campaign's `SOURCE_SHA256SUMS`. Apply
`key-permutation.patch` to the candidate tree and verify this campaign's
manifest. Build each native Release engine with CMake, Ninja and the
pinned formatter. Use the rationalized campaign's engine probe helper
for each included C++ probe.

    python3 probes/run_permutation_paths.py PRIOR CANDIDATE OUT --pairs 5
    python3 probes/run_composite_codec.py PRIOR CANDIDATE OUT --pairs 5 --scratch SCRATCH
    python3 probes/run_key_ddl.py PRIOR CANDIDATE OUT --pairs 7

[Preceding working source](../composite-primary-key-local-2026-12-06/README.md) ·
[Probe build helper](../native-rationalized-rss-local-2026-12-05/probes) ·
[Candidate patch](key-permutation.patch) · [Source digests](SOURCE_SHA256SUMS) ·
[Environment](environment.txt) · [Executable digests](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-key-permutation-local-2026-12-06/archived-observations.md)

- [Public SQL samples](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-key-permutation-local-2026-12-06/archived-observations.md) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-key-permutation-local-2026-12-06/archived-observations.md)
- [Codec samples](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-key-permutation-local-2026-12-06/archived-observations.md) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-key-permutation-local-2026-12-06/archived-observations.md)
- [DDL samples](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-key-permutation-local-2026-12-06/archived-observations.md) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-key-permutation-local-2026-12-06/archived-observations.md)

## Verification

Native Release and ASan/UBSan each passed 90 CTest entries. ThreadSanitizer
passed 13 concurrency entries and the separate competing writer fault.
The installed package consumer also passed.

The new oracles cover mixed and native shuffled deltas, exact key effects,
duplicates, gap limits, allocation cuts, pinned generations, stale-order
replacement after a same-size key edit and byte-exact catalog reopen.
The frontend tests verify early and late duplicate precedence at wide
schema bounds.

[Release](release-tests.log) · [ASan/UBSan](sanitizers-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Installed consumer](installed-consumer.log)
