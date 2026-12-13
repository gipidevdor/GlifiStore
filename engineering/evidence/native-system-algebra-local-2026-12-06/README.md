# System algebra and boundary refinement

GFS-EVID-NATIVE-SYSTEM-ALGEBRA-20261206 verifies source `e963cabf22c49e2a387cedf323ac7aeec4e91334`
with tree `f21ffcef3d5d36eb3be6b39d5da91e2a57bf0daf`. The [source patch](source.patch.gz) applied to
`066ecf2e6d23b88d7936fba22a57c47d325f17dc` reconstructs this tree. The [source digests](SOURCE_SHA256SUMS)
and [environment](environment.log) identify the verified source and host.

## Model and implementation

- The [system algebra](../../../docs/spec/models/system-algebra.md) relates input
  admission, logical values, ordered effects, ownership and publication across
  the runtime and tools. Each detailed model bounds the observations it owns.
- The parser and executor share one comparison spelling decoder. The eager
  quantifier and indexed membership share the final three-valued conversion.
  The SQL oracles check spelling, parameter order, NULL, empty input, duplicates,
  the first diagnostic and matching BIGINT results. The new differential
  witness for indexed membership is bounded to BIGINT.
- The dense catalog decoder and nullable or partitioned builders share the
  BIGINT summary type. A compile-time oracle checks 125 triples and every
  split, plus the empty dense tile and modular wrap. Transaction extent
  accounting verifies 216 predecessor, private and current combinations
  including the cap, inverse rebase and invalid-witness precedence. These
  checks supplement the existing disjoint-writer and file recovery oracles.
- The pool reuses one view of its published worker prefix for wake and join.
  A compile-time oracle independently visits 627 ordinary partition geometries
  plus maximum-size cases. The CLI's six descriptors round-trip through the
  command classifier and the assembled usage bytes at compile time.
- Storage oracles exercise segmented CRC32C and zero padding, three disjoint
  equal-extent replacements in two orders, and capped positional ranges at
  every split of the small grid. The model describes the conditions under
  which repeated redo produces the same page image. Existing crash and fault
  tests cover storage outcomes. File format, WAL and physical admission are
  unchanged.

## Native correctness

[Release](release-tests.log) and [ASan/UBSan](asan-tests.log) passed 91 and 91 entries. [TSan](races-tests.log) passed 14 concurrency entries and the [disjoint writer fault sweep](races-writer.log) passed 2 entries.

[Installed consumer](release-install.log) · [Static analysis](analyze-profile.log) ·
[Format](format-check.log) · [Documentation policy](documentation.log) ·
[Doxygen and site](pages.log) ·
[Build and test commands](verify.sh)

[Bounded fuzzing](fuzz-profile.log) used `scripts/dev.sh fuzz` in a clean
checkout of the same candidate with `GLIFISTORE_FUZZ_CXX` set to the installed
Homebrew LLVM compiler. Apple Clang remains the compiler for the other profiles.
The Homebrew compiler first rejected pre-existing omitted aggregate fields under
`-Werror`. The [retained diagnostic](fuzz-initial-diagnostics.log.gz) identifies the
warning. For fuzzing only, `cmake --preset fuzz -G Ninja` sets `CMAKE_CXX_FLAGS`
to `-Wno-error=missing-designated-field-initializers`, which keeps the warning
visible. The checked-in profile and its safety instrumentation were unchanged.
The frontend and catalog harnesses completed 10,000 executions each. The snapshot
harness completed 4,045 before its configured elapsed-time limit.
[SQL frontend](fuzz-sql_frontend.log.gz) · [Catalog decoder](fuzz-catalog_decoder.log.gz) ·
[Snapshot file](fuzz-snapshot_file.log.gz)

## Protected native measurements

The [native qualifier](../../qualify_native_performance.py) refreshed the
configured Release builds and linked each probe against its own source and
archives. The [fifteen protected measures](../../native-performance-invariants.json)
use the fixed baseline `6b1420cd3731fa40292ab30163103155dc92fd9e` and the existing paired limits. The compound
memory DELETE remains an additional 21-pair control. The finite law checks do
not enter the timed code. Results apply to these workloads and host.

| Workload | Unit | Baseline median | Candidate median | Paired candidate/baseline |
| --- | --- | ---: | ---: | ---: |
| Unary TEXT point, file | µs | 0.583 | 0.625 | 1.072 |
| Unary TEXT interval, file | µs | 1.645 | 1.708 | 1.038 |
| Composite TEXT AND, file | µs | 0.792 | 0.792 | 1.001 |
| Composite TEXT interval, file | µs | 1.833 | 1.834 | 1.023 |
| Mixed nullable BIGINT page | µs | 139.083 | 142.042 | 1.037 |
| Unary memory DELETE, 21 pairs | µs | 9.083 | 8.334 | 0.875 |
| Composite memory DELETE, 21 pairs | µs | 14.083 | 12.458 | 0.953 |
| Composite file write peak RSS | MiB | 35.578 | 35.609 | 1.001 |

[Qualification decisions](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-system-algebra-local-2026-12-06/gate/qualification.json) · [Provenance](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-system-algebra-local-2026-12-06/gate/provenance.json) ·
[Seven-pair summary](https://github.com/gipidevdor/GlifiStore/blob/e5c26efa4f48145f7ab05b0e353060a8bf155705/engineering/evidence/native-system-algebra-local-2026-12-06/gate/summary-7.csv) · [Seven-pair observations](https://github.com/gipidevdor/GlifiStore/blob/e5c26efa4f48145f7ab05b0e353060a8bf155705/engineering/evidence/native-system-algebra-local-2026-12-06/gate/paired-7.jsonl.gz) ·
[Twenty-one-pair summary](https://github.com/gipidevdor/GlifiStore/blob/e5c26efa4f48145f7ab05b0e353060a8bf155705/engineering/evidence/native-system-algebra-local-2026-12-06/gate/summary-21.csv) · [Twenty-one-pair observations](https://github.com/gipidevdor/GlifiStore/blob/e5c26efa4f48145f7ab05b0e353060a8bf155705/engineering/evidence/native-system-algebra-local-2026-12-06/gate/paired-21.jsonl.gz)

Use the [development guide](../../../docs/development/reference-comparison.md#protected-native-measurements)
to reproduce the comparison.
