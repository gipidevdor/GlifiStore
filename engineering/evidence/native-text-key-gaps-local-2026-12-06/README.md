# Specialized TEXT primary-key paths on Apple M4

GFS-EVID-NATIVE-TEXT-KEY-GAPS-20261206 measures the native C++23 Release
revision `70cbf95dcc1ca58ef0c92bbfc6c565bdeb99f7cd` and tree
`58e9bb3d464dd33ec9ce3d4cc5afabb9b6e85213`. Reconstruct the tree by applying
the [binary source patch](source.patch.gz) to
`20673ca1015cd17e41ffd5722b7ee2bd5966afba`. The [source digests](SOURCE_SHA256SUMS)
and [environment](environment.log) identify the exact inputs.

## Changes and bounds

- The ordered append path admits single TEXT and composite keys. It checks
  the first batch key against the live prefix and compares consecutive keys
  within the batch. Positional TEXT and BIGINT batches borrow the bound
  cells, validate their encoded extent and stage one owned array. Duplicate
  keys, inversions and unsupported shapes retain ordinary validation and
  diagnostic precedence. The prior path for a single TEXT key revalidated
  the accumulated prefix for each batch.
- The parser retains one exact ASCII syntax entry per calling thread. It
  extends admission from 1,024 to 2,048 input bytes only for implicit-column
  positional INSERTs capped at 512 parameter cells. The measured composite
  batch has 1,050 input bytes and 384 cells. Every execution binds against
  the live catalog and its own parameter span.
- Catalog replay retains a verified sorted ordinal range for unary TEXT.
  The compound equality route also recognizes a conjunction that supplies
  every key component. The typed comparison borrows bytes from the row
  owner. Point hits and misses now search that order in logarithmic row
  comparisons. Unordered or ineligible representations use the existing
  membership or general SELECT route.
- The [ordered range model](../../../docs/spec/models/ordered-text-range-select.md)
  admits exact bytewise bounds after SQL binding and locates them with two
  binary searches. It accounts for original work, result bytes and
  ordering before materializing the selected window. This avoids scanning
  the catalog and sorting the matching rows for the admitted shape.
- The mixed TEXT/BIGINT codec reads admitted cells into their destination
  and emits the same tagged TEXT bytes in one checked extent. A uniform
  row extent is proved while encoding or decoding. For the admitted
  non-key BIGINT tail, an UPDATE maps the located ordinal to its eight
  existing payload bytes. The fixed-point redo and root publication
  barriers retain their existing contract.

The point and order paths reuse the existing row owner without a second
copy of key strings or a new format. The order proof is generation-bound.
The speedup comes from removing scans, comparisons and repeated parsing.
This campaign adds no processor-specific kernel or worker dispatch.

## Paired observations

The exact [probe sources, controls and reproduction commands](../native-text-primary-local-2026-12-06/README.md#reproduction)
are shared with the prior campaign. Both campaigns use 1,000 and 100,000
rows, one caller, identical TEXT keys and a non-null BIGINT payload. There
are seven fresh process pairs for each mode and key shape, with a second
prepare-per-call reference read control at 100,000 rows. File writes use
the same durability settings and include WAL retirement for both engines.
The read and write probes check every timed result or final mutation
witness. A fresh process with a prewarmed filesystem cache measures reopen
and first lookup. The accepted observations are descriptive process
medians for this host and fixture.

| At 100,000 rows | Unit | Previous TEXT | Current TEXT | Reference TEXT | Previous pair | Current pair | Reference pair |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Warm file point hit | µs | 1,185.125 | 0.625 | 1.750 | 0.958 | 0.625 | 1.833 |
| Warm file point miss | µs | 1,179.458 | 0.417 | 1.520 | 0.708 | 0.458 | 1.625 |
| Warm file compound conjunction | µs | — | — | — | 24,684.625 | 0.791 | 1.875 |
| Ordered file interval, 16 rows | µs | 1,400.500 | 1.625 | 3.958 | 40,679.437 | 1.875 | 4.834 |
| Memory batch INSERT | ms | 2,314.651 | 3.812 | 23.724 | 48.505 | 6.078 | 30.092 |
| File batch INSERT through WAL retirement | ms | 2,208.250 | 26.005 | 56.010 | 74.932 | 32.998 | 69.029 |
| File point UPDATE through WAL retirement | ms | 35.954 | 15.023 | 11.985 | 21.983 | 16.975 | 11.952 |
| File point DELETE through WAL retirement | ms | 38.361 | 20.939 | 11.948 | 24.950 | 24.999 | 14.036 |
| Warm reopen and first key | ms | 6.994 | 3.253 | 0.614 | 10.639 | 7.131 | 0.729 |
| Fresh reopen peak RSS | MiB | 14.516 | 14.562 | 6.188 | 19.453 | 19.516 | 6.188 |

[Archived complete summary and observations](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-text-key-gaps-local-2026-12-06/archive.md)

At 100,000 rows, the largest former gaps were ordered append, unary
reopened lookup, compound conjunction and interval materialization. The
new paths lead the reference in those measured file cases. The
100,000-row file INSERT preparation medians were 3.829 ms for unary TEXT
and 6.672 ms for the pair. The previous preparation medians were
2,186.856 ms and 48.348 ms respectively. The paired ratios and
prepare-per-call controls appear in the summary.

Point UPDATE and DELETE retain four file synchronization boundaries.
An admitted tail UPDATE publishes the changed page images. A DELETE
that removes a row still encodes the whole catalog and can shift later
rows across pages. The recorded file point mutations remain slower.
The first fixed patch on the larger composite file materializes its
deferred payload to verify the predecessor checksum. The earlier full
rewrite checked the predecessor in windows and discarded the serialized
successor. The new shared fixed-patch path retains that checked payload
until an ordinary publication or close. In the complete composite
write workload peak RSS was 35.59 MiB, from 31.73 MiB previously and
20.56 MiB on the reference. The unary workload peak fell from 30.73 to
24.36 MiB, with 16.08 MiB on the reference. These are process peaks over
the measured write workload, with stage residency inferred from the
actual storage path.

Reopen still validates the full checkpoint and materializes owning TEXT
cells before publishing. The codec improves that CPU cost while the
reopen RSS gap remains. In memory, unary UPDATE measured 33.208 µs
against the previous 30.584 µs and the reference 15.125 µs. The observed
range of seven native processes was 25.959 to 44.876 µs. The composite
UPDATE fell from 32.459 to 29.167 µs and still trails 18.208 µs. Neither
operation changes its publication contract.

The results cover short ASCII keys and an ordered delta without a
consolidated base. New exact oracles also cover variable-length and
embedded-NUL input. A unary file delta with unordered keys still
falls back. Arbitrary TEXT predicates, long operands whose exact SQL
work is unproven, other layouts and filesystem caches were outside
the measured specialization.

## Native verification

Verification ran against the measured revision. [Release](release-tests.log)
and [ASan/UBSan](asan-tests.log) cover the integrated matrix.
[TSan](races-tests.log) and the [competing-writer sweep](writer-fault-tests.log)
exercise the declared concurrency and fault profiles. The
[static analysis profile](analyze.log), [installed consumer](installed-consumer.log),
[format check](format-check.log) and [documentation check](documentation.log)
also passed. These checks cover admitted and declined key shapes, exact
limits and diagnostics, pinned owner equivalence and canonical catalog
bytes. See [verification commands](verification-commands.log).
