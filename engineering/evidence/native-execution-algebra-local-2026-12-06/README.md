# Execution algebra and shared physical strategies

GFS-EVID-NATIVE-EXECUTION-ALGEBRA-20261206 verifies source `6b1420cd3731fa40292ab30163103155dc92fd9e`
with tree `5717c2a5652a50afa0fb29536197f84620864dc1`. The [source patch](source.patch.gz) applied to
`70cbf95dcc1ca58ef0c92bbfc6c565bdeb99f7cd` reconstructs the tree. See the [source manifest](SOURCE_SHA256SUMS)
and [native environment](environment.log).

## Refined operators

- A determined comparison is a set of accepted order signs. Reflection and
  complement are implemented once for ordinary, bound and typed predicates.
  The same nullable row fold accepts a strategy for reading the next field.
- IN, NOT IN, ANY and ALL share the eager quantified reduction. The next
  operand is evaluated and charged even after a decisive result.
- Complete compound points and TEXT key intervals share the bounded
  left-to-right conjunction traversal. Each strategy requires its own
  complete key shape and proves that a skipped comparison cannot change
  an outcome or its debit.
- Ordering policies supply their scalar comparator to one lexicographic
  fold. Ordered BIGINT and TEXT windows share work admission and pagination,
  retaining their distinct proofs about payload bytes and owner layout.
- Ordinary, append, point and delete paths share one scoped write-set
  guard. A decline or exception removes a provisional write-set entry.
  Each strategy installs its checked candidate in its own scope and
  retains the successful registration.

See the [execution algebra model](../../../docs/spec/models/execution-algebra.md)
for the reference operators, physical admissibility and effect ordering.

## Native correctness

The [Release suite](release-tests.log) and [ASan/UBSan suite](asan-tests.log)
each passed 91 entries. [TSan](races-tests.log) passed 14 concurrency
entries and the [competing-writer sweep](races-writer.log) passed two
entries. The [static analysis profile](analyze-profile.log) and
[installed consumer](release-install.log) passed.
[Format](format-check.log) · [Documentation](documentation.log) ·
[Build and verification commands](verify.sh)

The oracles compare ordinary and typed row predicates with reflected
operands, NULL, signed extrema and identical result windows. They compare
membership and quantified forms, including a decisive prefix followed
by two differently failing operands. Reassociated and reordered key
conjunctions preserve admitted results and fallback diagnostic order.
The mutation test observes that a failed append leaves the target
revision available to another transaction. It also checks that a successful
append invalidates that peer's observation.

## Paired native observations

Both arms are native Release builds of the recorded source, with the
same probe code and a single configured SQL caller. The runner alternates
seven fresh process pairs per workload. The TEXT probes reuse the
[fixture and oracles](../native-text-primary-local-2026-12-06/README.md#fixture-and-timing)
for 100,000 rows with one or two key columns. File write totals include
WAL retirement. The mixed-layout controls use the existing
[SELECT RSS probe](../../../benchmarks/select_rss.cpp), with a base of
32,768 rows and a 17-row delta. That probe times after parsing and setup.
Its reported high-water RSS includes the process's fixture and verification.
The TEXT write probe records peak RSS before the final oracle.

| Workload | Unit | Previous median | Current median | Paired current/previous |
| --- | --- | ---: | ---: | ---: |
| Composite TEXT AND, file | µs | 0.792 | 0.792 | 1.001 |
| Composite TEXT interval, file | µs | 1.917 | 1.833 | 0.957 |
| Mixed BIGINT nullable page | µs | 128.333 | 129.875 | 1.012 |
| Mixed BIGINT count | µs | 93.958 | 94.500 | 1.009 |
| Composite batch INSERT, memory | ms | 6.384 | 6.450 | 0.981 |
| Composite TEXT DELETE, memory | µs | 12.583 | 15.250 | 1.212 |
| Unary TEXT DELETE, memory, 21-pair check | µs | 8.375 | 8.875 | 1.044 |
| Composite TEXT file write peak RSS | MiB | 35.594 | 35.547 | 0.999 |

The measured peak RSS median ratios ranged from 0.9981 to 1.0019. The unary memory DELETE received 21 additional pairs after a diagnostic build with a callable installer showed measurable overhead. The retained revision uses the scoped registration guard in the caller's staging routine.

[Archived complete summary and observations](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-execution-algebra-local-2026-12-06/archive.md)

The observations describe these workloads and source revisions on the
recorded host.

## Reproduction

Build both recorded revisions with the native Release configuration.
Arrange the candidate checkout as `$SCRATCH/source`, the candidate Release
build as `$SCRATCH/release`, and the four prior static libraries as
`$SCRATCH/baseline`. Copy the earlier TEXT campaign's `common`, `reads`
and `writes` directories into `$SCRATCH/probes/sources`. Put
`benchmarks/select_rss.cpp` there and create `$SCRATCH/probes/prior`
and `$SCRATCH/probes/current`. Write the candidate revision as line one
of `$SCRATCH/identity` and the prior revision to `$SCRATCH/base`.

```sh
bash "$EVIDENCE/build-probes.sh" "$SCRATCH" "$ROOT"
python3 "$EVIDENCE/measure.py" "$SCRATCH/probes" \
  "$ROOT/engineering/evidence/native-text-primary-local-2026-12-06/run-campaign.py" \
  "$SCRATCH/paired-raw.jsonl" "$SCRATCH/summary.csv"
python3 "$EVIDENCE/measure.py" confirm-delete "$SCRATCH/probes" \
  "$ROOT/engineering/evidence/native-text-primary-local-2026-12-06/run-campaign.py" \
  "$SCRATCH/delete-confirmation.jsonl" "$SCRATCH/delete-confirmation.csv"
```

The recorded build argument files identify the two linked archive sets.

## Checking the performance invariants

The [native performance contract](../../native-performance-invariants.json)
pins this accepted revision for comparisons with future candidates. It fixes
the host, the probe and fixture digests, the protected measurements and the
pair count for each. The same-output and first-failure invariants remain in
the SQL and transaction tests. The performance limits measure paired latency
and peak RSS against the accepted Release build.

Use the same probe build convention with the contract's baseline revision
in `$SCRATCH/base`. Create an empty `$OUTPUT` directory and run the live gate.

```sh
python3 "$EVIDENCE/measure.py" verify "$ROOT/engineering/native-performance-invariants.json" \
  "$SCRATCH/probes" "$ROOT/engineering/evidence/native-text-primary-local-2026-12-06/run-campaign.py" \
  "$OUTPUT"
```

The check returns success for every admitted limit, status 1 for a measured
regression, and status 2 when provenance or measurement is inconclusive.
A self-comparison of the accepted revision passed all 15 limits. Negative
controls rejected an incompatible baseline, a ratio above the limit, and a
missing arm. [Live control](invariant-positive.log) ·
[Provenance rejection](invariant-negative.log) · [Limit checks](invariant-limit.log)
