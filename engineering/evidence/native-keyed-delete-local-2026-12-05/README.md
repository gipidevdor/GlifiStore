# Native keyed DELETE on Apple M4

GFS-EVID-PRIMARY-KEY-DELETE-20261205 compared the prior GlifiStore source,
the measured candidate and the independent reference library 3.54.1. The host was
Apple M4, arm64, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0 and
Release. File fixtures ran on internal solid-state APFS. The timed populations
ran serially and rotated backend order across triples. [Environment](environment.log) ·
[Run interval](runner.log) · [Baseline source](BASE_SOURCE_SHA256SUMS) ·
[Candidate source](SOURCE_SHA256SUMS) · [Candidate patch](source.patch)

## Comparable outcomes

The probe covers 28 populations and 252 verified triples. Each measured
operation runs in a fresh process. Ordered fixtures use 1,000 or 100,000 rows
in memory and on file with a hit at the first, middle or last ordinal, or a
miss. The indirect memory control prepares a reverse physical order. The
separate warm control on 100,000 ordered memory rows executes three DELETE
misses with the exact SQL text and rolls the warmup transaction back. The
reference uses prepare and finalize for the timed call. The operands and
expected SQL values are the same in all three variants.

Each probe verifies the affected count, column labels, every surviving typed
row and the precise order returned by its verification query. File fixtures
repeat the check after reopening. The runner independently checks the result
digests and the aggregate audit reconciles every measured summary. Begin and
DELETE form the preparation interval. The reference file COMMIT and explicit
checkpoint have separate intervals. The reference requests WAL, FULL
synchronous and full synchronization for commit and checkpoint. The file
totals include retirement of the WAL on both engines. Process peaks include
fixture setup, and the total peak includes verification.
[Archived raw measurements](https://github.com/gipidevdor/GlifiStore/blob/e01957ee387378040ed561adf8fd346290f8fde8/engineering/evidence/native-keyed-delete-local-2026-12-05/paired.jsonl) ·
[Archived summary](https://github.com/gipidevdor/GlifiStore/blob/e01957ee387378040ed561adf8fd346290f8fde8/engineering/evidence/native-keyed-delete-local-2026-12-05/summary.csv) ·
[Audit](reconciliation.log)

## Archived median total latencies at 100,000 rows

| Scenario | GlifiStore before | GlifiStore after | Reference |
| --- | ---: | ---: | ---: |
| Ordered, first, memory, cold SQL | 21.303 ms | 7.667 µs | 13.543 µs |
| Ordered, middle, memory, cold SQL | 21.459 ms | 8.083 µs | 12.124 µs |
| Ordered, last, memory, cold SQL | 20.840 ms | 8.458 µs | 26.333 µs |
| Ordered, miss, memory, cold SQL | 11.790 ms | 6.375 µs | 9.666 µs |
| Ordered, first, memory, warm SQL | 21.375 ms | 2.751 µs | 5.167 µs |
| Indirect, middle, memory, cold SQL | 22.061 ms | 33.708 µs | 14.458 µs |
| Ordered, first, file | 42.423 ms | 21.020 ms | 11.312 ms |
| Ordered, middle, file | 39.383 ms | 18.042 ms | 11.984 ms |
| Ordered, last, file | 38.422 ms | 17.020 ms | 11.967 ms |
| Ordered, miss, file | 28.982 ms | 14.991 ms | 38.0 µs |

For the first ordered hit on file, preparation falls from 21.202 ms to
18.125 µs. The reference prepares in 27.917 µs. The GlifiStore commit stays
near 21 ms while the dense wire sequence shifts after the deleted row. In the
miss case GlifiStore still durably advances the generation and preserves table
revision conflicts. The reference leaves no WAL frames for its miss.

The first cold hit at 100,000 rows reduces GlifiStore's memory process peak
from 36.81 to 30.58 MiB and file process peak from 39.52 to 33.06 MiB. The
reference peaks for these fixtures are 14.61 and 14.73 MiB respectively.
The resource observations are tied to the fixture and verification API.

## ARM64 code generation

The ordered path removes the survivor traversal. The indirect path keeps
key order and transfers two contiguous runs of 32-bit ordinals, decrementing
positions that follow the deleted row. Apple Clang vectorizes the transfer
with ARM64 NEON instructions in the actual product function. The exact
oracle and isolated comparison cover tails and unaligned spans. Explicit
intrinsics had higher latency on the short tested inputs and were within
one percent of the generated transfer at 100,000 ordinals. The product uses
the measured C++ loop. [Ordinal transfer evidence](ordinal/README.md)

## Reproduction

Use the base revision `55972c3dba4aef83706eb39298d5efa12f84f714`. The prior
comparison's source patch reconstructs the baseline since it includes the
previous verified working changes. This campaign's patch reconstructs the
candidate from the same revision. The source manifests identify both exact
inputs. Compiler configuration from archives reports revision `unknown`.
The adapters use the same probe and stock Release flags with the respective
native libraries and the same reference development package.

```sh
sh reproduce.sh "$BASELINE_TREE" "$CANDIDATE_TREE" "$REFERENCE_PREFIX" "$NEW_RESULTS_DIRECTORY"
```

[Archived baseline compile commands](https://github.com/gipidevdor/GlifiStore/blob/e01957ee387378040ed561adf8fd346290f8fde8/engineering/evidence/native-keyed-delete-local-2026-12-05/baseline-compile-commands.json) ·
[Archived candidate compile commands](https://github.com/gipidevdor/GlifiStore/blob/e01957ee387378040ed561adf8fd346290f8fde8/engineering/evidence/native-keyed-delete-local-2026-12-05/candidate-compile-commands.json) ·
[Baseline probe build](before.build-argv.json) · [Candidate probe build](after.build-argv.json) ·
[Adapter binary identity](binary-identity.json)

The [operational model](../../../docs/spec/models/primary-key-delete.md)
sets the admitted guards and physical cell bound. The paired measurements
cover single DELETE preparation, commit and process peak. Bulk deletion,
other predicates and physical power-loss qualification retain separate scope.

## Integrated verification

Release and ASan/UBSan each passed all 80 checks. TSan passed all 12 checks
in the concurrency profile. A separate TSan invocation passed the writer
fault suite and its formatting prerequisite. The keyed-miss witness checked
exact bytes at 24 returned-error boundaries, including the subsequent reopen.
[Release](release-tests-final.log) · [ASan and UBSan](sanitizer-tests-final.log) ·
[TSan](tsan-tests-final.log) · [Writer fault suite under TSan](tsan-delete-fault-final.log) ·
[Artifact checksums](SHA256SUMS)
