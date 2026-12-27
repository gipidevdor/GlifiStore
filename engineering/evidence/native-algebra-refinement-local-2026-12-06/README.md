# Canonical SQL and packed-storage strategies

GFS-EVID-NATIVE-ALGEBRA-REFINEMENT-20261206 verifies source `8ca56a21d094ffc1f7c039431fa24dd141d2b4dc`
with tree `3ca06e30895c60eb09f022953e2aa3219b4885f4`. The [source patch](source.patch.gz) applied to
`6b1420cd3731fa40292ab30163103155dc92fd9e` reconstructs the tree. Its [source manifest](SOURCE_SHA256SUMS)
and [native environment](environment.log) identify the measured build.

## Reused laws and boundaries

| Area | Shared semantic law and physical strategies |
| --- | --- |
| Boolean and quantified predicates | The SQL chain FALSE, UNKNOWN, TRUE supplies AND, OR and negation. Membership, quantified comparison and scalar or tuple ranges use those verdicts after evaluation in source order. |
| Point, range and write predicates | One borrowed column-argument pair records orientation. The typed reader selects an admitted argument domain. The dedicated unary binder and the shared composite binder apply the same fixed-work proof. Range scans and key windows share the relation's endpoint side and inclusivity. |
| Join keys and ordering | Merge-key comparison uses the first nonzero scalar comparison from the same lexicographic fold as row ordering. The comparison callback retains the join work charge and TEXT comparator. |
| Private rows | The shared boxed-block clone constructs survivors in their original order and initializes omitted destinations as NULL. UPDATE and DELETE reuse that clone. A private block clears the row in place. |
| Index pages | Leaf and branch strategies use one occupancy partition law. Leaf cuts retain every key and branch cuts promote one. Both retain the first permitted minimum and terminate when monotone byte counts rule out improvement. |
| Qualification | The stable runner relates each clean revision and its own Release archives to newly linked probes. It checks pinned inputs, link flags, complete observations, order and exact ratios before acceptance. |

The [execution algebra model](../../../docs/spec/models/execution-algebra.md)
retains effect ordering. The [packed partition model](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/models/index-branch-page.md)
keeps the existing layouts and earliest admissible split. Transaction
publication, WAL processing and worker ownership retain their own models
and verification suites.

## Verification

[Release](release-tests.log) and [ASan/UBSan](asan-tests.log) each passed
91 entries. [TSan](races-tests.log) passed 14 concurrency entries and the
[writer fault sweep](races-writer.log) passed two entries. The
[static analysis profile](analyze-profile.log) and
[installed consumer](release-install.log) passed.
[Format](format-check.log) · [Documentation](documentation.log) ·
[Build and test commands](verify.sh)

The oracles exercise the whole three-valued Boolean table, retention of the
first fallible operand, a pinned row block, allocation failure and the next
private edit. The page split oracle compares both strategies against an
exhaustive cut search, including varying weights and equal minima.
[Offline qualification proof](tooling-proof.log) verifies pairing, exact
limits, instrumentation and provenance rejection. Reproduce it with
`python3 tooling-proof.py "$ROOT"`.

## Native qualification

Both arms use a clean native Release checkout from the recorded revision.
The [qualification record](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-algebra-refinement-local-2026-12-06/gate/qualification.json) covers the protected
cases from the [pinned contract](../../native-performance-invariants.json).
The 21-pair trace includes the protected unary DELETE and a separate
composite control. The contract reference revision and its latency and RSS
limits are preserved. The first combined revision failed the unary DELETE
limit. Crossed archive tests isolated an interaction between its execution
object and mutation object. The revised candidate keeps the direct unary
binder with the same comparison proof. The qualification below measures this
revision against the same fixed limits.

| Workload | Unit | Previous median | Current median | Paired current/previous |
| --- | --- | ---: | ---: | ---: |
| Composite TEXT AND, file | µs | 0.750 | 0.792 | 1.000 |
| Composite TEXT interval, file | µs | 1.833 | 1.875 | 1.023 |
| Composite memory INSERT | ms | 6.064 | 6.663 | 1.023 |
| Unary memory DELETE, 21 pairs | µs | 8.667 | 8.416 | 0.981 |
| Composite memory DELETE, 21 pairs | µs | 14.583 | 12.876 | 0.869 |
| Composite file write peak RSS | MiB | 35.578 | 35.609 | 1.001 |
| Branch split, 4 KiB | µs | 1.540 | 1.460 | 0.953 |
| Branch split, 16 KiB | µs | 6.191 | 5.874 | 0.947 |
| Leaf split, 4 KiB | µs | 1.911 | 1.885 | 0.990 |
| Leaf split, 16 KiB | µs | 7.202 | 7.104 | 0.985 |
| Boxed composite block detachment and deletion | ns | 1,084 | 667 | 0.616 |
| Boxed unary block detachment and deletion | ns | 667 | 542 | 0.813 |

[Paired SQL summary](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-algebra-refinement-local-2026-12-06/archive.md#summary-7-csv) · [Seven-pair observations](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-algebra-refinement-local-2026-12-06/archive.md#paired-7-jsonl-gz) ·
[DELETE confirmation summary](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-algebra-refinement-local-2026-12-06/archive.md#summary-21-csv) · [Twenty-one-pair observations](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-algebra-refinement-local-2026-12-06/archive.md#paired-21-jsonl-gz) ·
[Build and probe provenance](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-algebra-refinement-local-2026-12-06/gate/provenance.json)

The standalone [composite](boxed/README.md) and [unary](boxed-unary/README.md)
boxed block controls time the private physical mutation with the predecessor pinned. It excludes SQL preparation
and commit. The [index split control](index/README.md) times checked split
operations using the actual previous and candidate archives. Its oracle
verifies the chosen boundary and encoded images outside the timed interval.
[Index results](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-algebra-refinement-local-2026-12-06/archive.md#index-split-summary-csv) · [Index observations](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-algebra-refinement-local-2026-12-06/archive.md#index-split-raw-csv-gz)

The [development guide](../../../docs/development/reference-comparison.md#protected-native-measurements)
reproduces qualification against the pinned source. Keep benchmark capacities,
pair counts and result oracles fixed across the arms.
