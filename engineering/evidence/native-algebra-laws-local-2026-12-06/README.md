# Execution laws and checked window work

GFS-EVID-NATIVE-ALGEBRA-LAWS-20261206 verifies source `066ecf2e6d23b88d7936fba22a57c47d325f17dc`
with tree `c5f8cddb2730e5129bf5b1ead7e2387cdebcd07e`. The [source patch](source.patch.gz) applied to
`8ca56a21d094ffc1f7c039431fa24dd141d2b4dc` reconstructs the tree. The [source manifest](SOURCE_SHA256SUMS)
and [environment](environment.log) identify the verified source and host.
The native performance baseline remains `6b1420cd3731fa40292ab30163103155dc92fd9e`.

## Laws and refinement checks

- The [execution algebra](../../../docs/spec/models/execution-algebra.md)
  distinguishes a value law from a law about evaluation. The latter accounts
  for source order, the first observable error, shared work and ownership.
- The scalar tests compile explicit order and Boolean truth tables,
  reflection, complement, De Morgan and distributive laws. They verify
  the value and visited prefix of 2,343 row folds. Those are all words of
  length zero through four over the five field-order symbols in each of
  the three comparison modes.
- Point and TEXT interval predicates carry the logical debit of their
  completed, admitted key conjunction. Tuple equality records its own
  bound debit. A malformed or incomplete shape declines before it can
  charge statement work.
- The [direct window plan](../../../docs/spec/models/select-ordering.md)
  records the clipped subrange and its predicate, emitted, discarded and
  sort work. The admitted plan checks containment, caps and arithmetic.
  Its streaming and exhausted ordered boundaries are tested at compile
  time. The BIGINT path preserves the staged debit. The TEXT path
  settles it after its separate byte proof.
- [Packed partitions](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/models/index-branch-page.md)
  state byte conservation and the reflected tie rule. Six compile-time
  cases cover both policies, a unique optimum, ties and infeasibility.
  The exhaustive runtime reference still checks the earliest feasible
  minimizing cut. The [copy-on-write model](../../../docs/spec/models/delta-row-directory.md)
  states the corresponding visible sequence and pinned-owner contract.

The engine test places division and overflow in opposite source orders
after a false prefix in a declined TEXT window. It observes the first
failure of each form. The other window oracles compare ordinary and
specialized output and exercise exhausted offsets and shared work limits.

## Native correctness

[Release](release-tests.log) and [ASan/UBSan](asan-tests.log) each passed
91 entries. [TSan](races-tests.log) passed 14 concurrency entries and the
[writer fault sweep](races-writer.log) passed two entries. The
[static analysis profile](analyze-profile.log) and
[installed consumer](release-install.log) passed.
[Format](format-check.log) · [Documentation](documentation.log) ·
[Build and test commands](verify.sh)

## Protected native measurements

The [native qualifier](../../qualify_native_performance.py) refreshed the
configured Release builds and linked each probe against its own source and
archives. The [fifteen protected measures](../../native-performance-invariants.json)
use the same host, fixtures, baseline and one-sided limits. The compound
memory DELETE remains an additional 21-pair control.

| Workload | Unit | Baseline median | Candidate median | Paired candidate/baseline |
| --- | --- | ---: | ---: | ---: |
| Unary TEXT interval, file | µs | 1.667 | 1.625 | 0.976 |
| Composite TEXT AND, file | µs | 0.791 | 0.792 | 1.000 |
| Composite TEXT interval, file | µs | 1.833 | 1.833 | 1.000 |
| Mixed nullable BIGINT page | µs | 140.750 | 139.333 | 0.977 |
| Unary memory DELETE, 21 pairs | µs | 9.292 | 8.333 | 0.914 |
| Composite memory DELETE, 21 pairs | µs | 14.917 | 12.876 | 0.858 |
| Composite file write peak RSS | MiB | 35.578 | 35.578 | 1.000 |

[Qualification decisions](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-algebra-laws-local-2026-12-06/gate/qualification.json) · [Provenance](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-algebra-laws-local-2026-12-06/gate/provenance.json) ·
[Seven-pair summary](https://github.com/gipidevdor/GlifiStore/blob/8e062930367d1816f5731bf4cc4343543635b242/engineering/evidence/native-algebra-laws-local-2026-12-06/gate/summary-7.csv) · [Seven-pair observations](https://github.com/gipidevdor/GlifiStore/blob/8e062930367d1816f5731bf4cc4343543635b242/engineering/evidence/native-algebra-laws-local-2026-12-06/gate/paired-7.jsonl.gz) ·
[Twenty-one-pair summary](https://github.com/gipidevdor/GlifiStore/blob/8e062930367d1816f5731bf4cc4343543635b242/engineering/evidence/native-algebra-laws-local-2026-12-06/gate/summary-21.csv) · [Twenty-one-pair observations](https://github.com/gipidevdor/GlifiStore/blob/8e062930367d1816f5731bf4cc4343543635b242/engineering/evidence/native-algebra-laws-local-2026-12-06/gate/paired-21.jsonl.gz)

Reproduce the comparison using the
[development guide](../../../docs/development/reference-comparison.md#protected-native-measurements).
