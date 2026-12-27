# Native quality verification across the engine and CLI

GFS-EVID-NATIVE-QUALITY-REFINEMENTS-20261207 verifies source `8f954dbf1db1639fa4d05d2e52e4e951ff795502`
with tree `7024bd0230fad6ead14fa6f413bf076b1057201a`. The [source patch](source.patch.gz) applied to
`e5c26efa4f48145f7ab05b0e353060a8bf155705` reconstructs this tree. The [source digests](SOURCE_SHA256SUMS)
and [environment](environment.log) identify the source and host.

## Implementation and oracles

- Transaction, publication, worker and binding errors share the same optional
  diagnostic construction. The allocation cut checks that an indeterminate
  outcome retains its category and offset even when it cannot allocate text.
- The CLI explicitly checks its C++ output state and native file state. It
  avoids the implicit input-side flush and reuses an already observed output
  failure at exit. The CLI test checks single reporting on a closed descriptor
  and rollback before reporting a failed output during a transaction.
- DATE, TIME and signed offset parsing share bounded decimal-field decoding.
  The scalar oracle checks all 246 nondigit byte values at each date digit
  position and the spelling error before an invalid Gregorian value.
- BETWEEN uses the common comparable domain after binding its three operands.
  IN folds from FALSE and obtains UNKNOWN by comparing with a NULL. The SQL
  oracle covers NULL, empty quantifiers, numeric comparison and error order.
  Explicit initialization of joined sources also permits the standard LLVM
  fuzz profile to compile with warnings as errors.
- Commit and recovery share a linear ordered difference to inspect retained
  reserve credits. The dirty-image fixture checks exchanged sets, exact
  after-images and partial recovery. The pager computes the CRC of an all-zero
  allocation page using the existing zero advance. Header tests check the exact
  stored bytes for all four admitted page extents.

## Native correctness

[Release](release-tests.log) and [ASan/UBSan](asan-tests.log) passed 91 and 91 entries. [TSan](races-tests.log) passed 14 concurrency entries and the [disjoint writer fault sweep](races-writer.log) passed 2 entries.

[Installed consumer](release-install.log) · [Static analysis](analyze-profile.log) ·
[Format](format-check.log) · [Documentation policy](documentation.log) · [Doxygen and site](pages.log) ·
[Build and test commands](verify.sh)

[Bounded fuzzing](fuzz-profile.log) used `scripts/dev.sh fuzz` in a clean
checkout of the same candidate, with `GLIFISTORE_FUZZ_CXX` set to the installed
Homebrew LLVM compiler. Apple Clang built the other profiles. The harnesses
completed 10,000, 10,000, 3,817 executions within their configured limits, respectively.
[SQL frontend](fuzz-sql_frontend.log.gz) · [Catalog decoder](fuzz-catalog_decoder.log.gz) ·
[Snapshot file](fuzz-snapshot_file.log.gz)

## Protected native measurements

The [qualifier](../../qualify_native_performance.py) refreshed the native Release
builds and linked the exact probes against their own archives. The
[fifteen protected measures](../../native-performance-invariants.json) use
`6b1420cd3731fa40292ab30163103155dc92fd9e` as the fixed baseline. Case limits, host, probes and fixtures are
unchanged. The compound memory DELETE is a separate 21-pair control.

| Workload | Unit | Baseline median | Candidate median | Paired candidate/baseline |
| --- | --- | ---: | ---: | ---: |
| Unary TEXT point, file | µs | 0.583 | 0.583 | 1.000 |
| Unary TEXT interval, file | µs | 1.625 | 1.666 | 1.026 |
| Composite TEXT AND, file | µs | 0.770 | 0.792 | 1.029 |
| Mixed nullable BIGINT page | µs | 143.375 | 144.708 | 1.008 |
| Unary memory DELETE, 21 pairs | µs | 9.000 | 8.166 | 0.954 |
| Composite memory DELETE, 21 pairs | µs | 15.167 | 10.083 | 0.655 |
| Composite file write peak RSS | MiB | 35.594 | 35.562 | 0.999 |

[Decisions](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-quality-refinements-local-2026-12-07/gate/qualification.json) · [Provenance](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-quality-refinements-local-2026-12-07/gate/provenance.json) ·
[Seven-pair summary](https://github.com/gipidevdor/GlifiStore/blob/73f89538cdf30abf457e2d88c93a2208eb7804c9/engineering/evidence/native-quality-refinements-local-2026-12-07/gate/summary-7.csv) · [Seven-pair observations](https://github.com/gipidevdor/GlifiStore/blob/73f89538cdf30abf457e2d88c93a2208eb7804c9/engineering/evidence/native-quality-refinements-local-2026-12-07/gate/paired-7.jsonl.gz) ·
[Twenty-one-pair summary](https://github.com/gipidevdor/GlifiStore/blob/73f89538cdf30abf457e2d88c93a2208eb7804c9/engineering/evidence/native-quality-refinements-local-2026-12-07/gate/summary-21.csv) · [Twenty-one-pair observations](https://github.com/gipidevdor/GlifiStore/blob/73f89538cdf30abf457e2d88c93a2208eb7804c9/engineering/evidence/native-quality-refinements-local-2026-12-07/gate/paired-21.jsonl.gz)

## Zero-page checksum

The [probe](zero-page-crc.cpp) runs the preceding page checksum call and its
replacement against the same immutable all-zero span. Both primitive
implementations are unchanged from `e5c26ef`. An independent portable
checksum verifies each result and the accumulated values in every timed pair.
Apple Clang Release runs 20,000 calls per observation and alternates the order
of the nine pairs for each width. These observations measure the checksum
kernel in memory. Page writes and durability timing remain separate.

| Page bytes | Scan median ns/call | Advance median ns/call | Paired advance/scan |
| ---: | ---: | ---: | ---: |
| 4,096 | 249.65 | 1.94 | 0.0078 |
| 8,192 | 498.05 | 1.94 | 0.0039 |
| 16,384 | 996.43 | 1.94 | 0.0019 |
| 32,768 | 1,993.23 | 1.94 | 0.0010 |

[Paired checksum observations](https://github.com/gipidevdor/GlifiStore/blob/73f89538cdf30abf457e2d88c93a2208eb7804c9/engineering/evidence/native-quality-refinements-local-2026-12-07/zero-page-crc.csv)

To reproduce, link the probe against the candidate Release archives.

```sh
/usr/bin/clang++ -std=c++23 -O3 -DNDEBUG -Iinclude -Isrc \
  engineering/evidence/native-quality-refinements-local-2026-12-07/zero-page-crc.cpp \
  "$RELEASE/libglifistore_storage.a" "$RELEASE/libglifistore_foundation.a" \
  -framework CoreFoundation -o "$SCRATCH/zero-page-crc"
"$SCRATCH/zero-page-crc"
```
