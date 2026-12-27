# Native tool publication and engine cleanup

GFS-EVID-NATIVE-TOOL-QUALITY-20261207 verifies source `cfd5660068cd5e85c475b1ca02e2da050b6ae7c0`
with tree `e29380c50ac588d3a34cfd52b1640e0a14c5bf5b`. The [source patch](source.patch.gz) applied to
`8f954dbf1db1639fa4d05d2e52e4e951ff795502` reconstructs this tree. The [source digests](SOURCE_SHA256SUMS)
and [environment](environment.log) identify the source and host.

## Checked paths

- Grammar and assurance share the same staged writer. Grammar generation
  borrows its completed serialized buffer, checks the generation stream and
  replaces the selected regular output entry only after a checked close.
  The [tool proof](tool-proof.log) verifies identical 190,235-byte headers
  against the preceding source. A native file-size limit replaces the previous
  output with 1,024 partial bytes in that source and preserves all 26 original
  bytes in the candidate. A symbolic output is rejected and an independent
  hard-link peer retains its original bytes. The private stage is removed.
- GROUP BY and HAVING borrow their grouping names during binding and retain
  checked ordinals. The SQL witness exercises qualified long names, duplicate
  names, unknown columns and preservation of the first diagnostic.
- The paged boundary reuses the already verified envelope on its exact RootSet
  image. Its ordinary byte entry still verifies CRC and padding before the
  body. Wire and interruption tests verify the existing outcomes in both paths.
- A parked worker acknowledges through `atomic::wait` with acquire ordering.
  The initial acquire remains for a worker that is already complete. The test
  suite exercises reuse, overlap, an exception and acknowledgement before the
  caller releases its borrow.

## Native correctness

[Release](release-tests.log) and [ASan/UBSan](asan-tests.log) passed 91 and 91 entries. [TSan](races-tests.log) passed 14 concurrency entries and the [disjoint writer fault sweep](races-writer.log) passed 2 entries.

The [first TSan pass](races-initial-timeout.log) reached the configured 60-second
engine-test timeout while native builds were still running. The complete race
profile was repeated with the same executable and time limits.

[Installed consumer](release-install.log) · [Static analysis](analyze-profile.log) ·
[Format](format-check.log) · [Documentation policy](documentation.log) · [Doxygen and site](pages.log) ·
[Native profile commands](verify.sh)

[Bounded fuzzing](fuzz-profile.log) used `scripts/dev.sh fuzz` in a clean
candidate checkout with the installed LLVM. The frontend, catalog and
snapshot harnesses completed 10,000, 10,000, 3,201 executions within their configured limits.
[SQL frontend](fuzz-sql_frontend.log.gz) · [Catalog decoder](fuzz-catalog_decoder.log.gz) ·
[Snapshot file](fuzz-snapshot_file.log.gz)

The [tool proof script](tool-proof.sh) compiles both grammar sources and runs
exact byte comparisons and the file-size cut. The [grammar](coverage-grammar.log.gz)
and [assurance](coverage-assurance.log.gz) coverage excerpts identify the executed
staging branches separately. Directory name-attempt exhaustion and failure to
allocate during cleanup remain outside these fixtures. The isolated size cut
observes the actual write failure on the native filesystem.

## Historical protected native measurements

The [qualifier](../../qualify_native_performance.py) refreshed the native Release
builds and linked the exact probes against their own archives. The
[fifteen protected measures](../../native-performance-invariants.json) use
`6b1420cd3731fa40292ab30163103155dc92fd9e` as the fixed baseline. Case limits, host, probes and fixtures are
unchanged. The compound memory DELETE is a separate 21-pair control. The
measured cases cover the protected workloads.

| Workload | Unit | Baseline median | Candidate median | Paired candidate/baseline |
| --- | --- | ---: | ---: | ---: |
| Unary TEXT point, file | µs | 0.583 | 0.542 | 1.000 |
| Unary TEXT interval, file | µs | 1.625 | 1.666 | 1.000 |
| Composite TEXT AND, file | µs | 0.792 | 0.750 | 0.948 |
| Composite TEXT interval, file | µs | 1.833 | 1.875 | 1.000 |
| Mixed nullable BIGINT page | µs | 142.666 | 144.416 | 1.026 |
| Unary memory DELETE, 21 pairs | µs | 8.876 | 9.250 | 1.005 |
| Composite memory DELETE, 21 pairs | µs | 13.168 | 12.750 | 0.914 |
| Composite file write peak RSS | MiB | 35.594 | 35.594 | 1.000 |

[Decisions](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-tool-quality-local-2026-12-07/gate/qualification.json) · [Provenance](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-tool-quality-local-2026-12-07/gate/provenance.json) ·
[Seven-pair summary](https://github.com/gipidevdor/GlifiStore/blob/73f89538cdf30abf457e2d88c93a2208eb7804c9/engineering/evidence/native-tool-quality-local-2026-12-07/gate/summary-7.csv) · [Seven-pair observations](https://github.com/gipidevdor/GlifiStore/blob/73f89538cdf30abf457e2d88c93a2208eb7804c9/engineering/evidence/native-tool-quality-local-2026-12-07/gate/paired-7.jsonl.gz) ·
[Twenty-one-pair summary](https://github.com/gipidevdor/GlifiStore/blob/73f89538cdf30abf457e2d88c93a2208eb7804c9/engineering/evidence/native-tool-quality-local-2026-12-07/gate/summary-21.csv) · [Twenty-one-pair observations](https://github.com/gipidevdor/GlifiStore/blob/73f89538cdf30abf457e2d88c93a2208eb7804c9/engineering/evidence/native-tool-quality-local-2026-12-07/gate/paired-21.jsonl.gz)

Use the [development guide](../../../docs/development/reference-comparison.md#protected-native-measurements)
for the comparison command and workload constraints.
