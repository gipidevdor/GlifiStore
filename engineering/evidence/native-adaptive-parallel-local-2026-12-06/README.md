# Native adaptive preparation and packed reopen

GFS-EVID-NATIVE-ADAPTIVE-PARALLEL-20261206 compares the exact preceding
working source with the candidate on Apple M4 arm64.

- Eligible composite INSERT compares independent adjacent keys, sorts
  runs of incoming ordinals and merges disjoint ranges using checked rank
  boundaries. A strict ordered tail uses a caller-side check before
  worker acquisition. Workers borrow immutable cells and write disjoint
  output spans.
- Eligible UPDATE and DELETE prepare a one-bit-per-row predicate mask
  over immutable input. The caller waits for the mask and then settles
  the reference SQL work and mutations in encounter order.
- A filtered direct nullable COUNT can fuse matched rows and present
  values into two counters per range. The caller folds the counters,
  preserves the reference work debit and avoids an ordinal list.
- Packed BIGINT reopening decodes eligible byte ranges into stable
  disjoint private row slots. After joining, the reader admits complete
  tuples and reports failures in the original order.

Optional worker failures fall back to reference execution after
quiescence. Publication and persisted WAL operations use their existing
ordered authority. General expressions and other storage layouts retain
their existing schedules and limits. Packed decode uses the platform
CPU codec; this campaign qualifies no Metal dispatch.

## Matched native observations

Append clocks staging with parsed statements, verifies each merged
ordinal and includes lazy pool creation in its first observation. The
file measurement includes public open and its validations. Each sample
constructs a new database owner. Warm measurements follow the first
sample in the same process and the OS file cache is uncontrolled. The
codec phase starts with already loaded input bytes. COUNT checks
independent result values. The mutation probe measures staging before
commit and verifies both the private transaction and a pinned snapshot.

The following measurements compare the candidate's one and four
participants where the probe offers all three arms. Each median is from
five alternating or rotating matched process pairs.

| Composite append | Unit | Prior | Candidate 1 | Candidate 4 |
| --- | --- | ---: | ---: | ---: |
| 96-key control warm | µs | 3.000 | 3.500 | 3.584 |
| 96-key control first | µs | 16.334 | 16.916 | 15.125 |
| Near admission warm | µs | 150.708 | 151.000 | 70.792 |
| Near admission first | µs | 167.708 | 168.875 | 129.916 |
| Ordered tail warm | µs | 37.792 | 37.583 | 38.083 |
| Ordered tail first | µs | 50.542 | 49.958 | 48.959 |
| Interleaved warm | µs | 482.667 | 460.000 | 102.125 |
| Interleaved first | µs | 495.041 | 474.583 | 159.709 |
| Inverted BIGINT warm | µs | 518.000 | 497.625 | 137.417 |
| Inverted BIGINT first | µs | 541.333 | 526.792 | 198.917 |
| Inverted TEXT warm | µs | 1,177.666 | 1,172.583 | 660.125 |
| Inverted TEXT first | µs | 1,265.125 | 1,332.291 | 899.500 |

| Packed catalog | Unit | Prior | Candidate 1 | Candidate 4 |
| --- | --- | ---: | ---: | ---: |
| Short first codec | ms | 0.118 | 0.116 | 0.110 |
| Short first file open | ms | 0.366 | 0.377 | 0.342 |
| Narrow first codec | ms | 0.478 | 0.488 | 0.459 |
| Narrow first file open | ms | 1.168 | 1.124 | 1.149 |
| Near admission first codec | ms | 0.210 | 0.206 | 0.193 |
| Near admission first file open | ms | 0.593 | 0.599 | 0.542 |
| Medium first codec | ms | 0.741 | 0.720 | 0.566 |
| Medium first file open | ms | 1.975 | 1.929 | 1.709 |
| Wide first codec | ms | 2.817 | 2.857 | 2.232 |
| Wide first file open | ms | 6.578 | 7.450 | 6.776 |
| Large first codec | ms | 7.816 | 9.036 | 7.105 |
| Large first file open | ms | 19.723 | 24.402 | 22.813 |
| Large warm file open | ms | 18.784 | 24.454 | 15.136 |
| Large first file open, isolated repeat | ms | 20.027 | 24.438 | 22.889 |
| Large warm file open, isolated repeat | ms | 19.477 | 24.456 | 15.255 |
| Large file peak, isolated repeat | MiB | 109.281 | 109.266 | 109.703 |

An isolated repeat adds seven more matched process pairs for the largest
public reopen. The candidate improves repeated openings and reduces
first-call time versus its own serial control. The first public opening
still costs about 2.9 ms more than the prior build, with about 0.42 MiB
more peak residency in the isolated repeat.

The next comparisons match public shapes and options against the
preceding working source. The direct nullable COUNT changes both the
serial algorithm and the admitted multiworker schedule. The write
fixture records the size and peak before and after each staged operation.

| Scope | Unit | Prior | Candidate |
| --- | --- | ---: | ---: |
| Filtered COUNT expression | µs | 13,176.791 | 13,211.542 |
| Filtered COUNT mixed | µs | 12,945.542 | 260.708 |
| Filtered COUNT parallel | µs | 13,130.875 | 338.625 |
| Filtered COUNT same_column | µs | 13,083.417 | 117.792 |
| Filtered COUNT serial | µs | 15,460.875 | 1,314.000 |
| Filtered COUNT small | µs | 8.375 | 0.917 |
| update-small | ms | 0.065 | 0.069 |
| update-threshold | ms | 2.064 | 0.368 |
| update-large | ms | 16.215 | 2.763 |
| update-serial | ms | 16.381 | 16.898 |
| update-mixed | ms | 12.631 | 6.104 |
| delete-small | ms | 0.063 | 0.071 |
| delete-threshold | ms | 2.261 | 0.600 |
| delete-large | ms | 18.181 | 4.744 |
| delete-serial | ms | 18.095 | 18.940 |
| delete-mixed | ms | 9.982 | 3.434 |
| update-large peak | MiB | 10.484 | 10.500 |
| delete-large peak | MiB | 10.328 | 10.375 |

The below-threshold mutation controls took 4–8 µs longer to stage.
The expression COUNT control stayed within 0.04 ms of the prior median.

## Reproduction

Export `7e32b54bc63594e65008616d718f71e152fbe53c` into separate source
trees. Apply the composite campaign's `composite-candidate.patch` and
the preceding campaign's `key-permutation.patch` to both trees. Verify
the preceding source manifest. Apply `adaptive-parallel.patch` to the
candidate tree and verify this campaign's manifest. Build each native
Release engine with CMake, Ninja and the pinned formatter. Use the
rationalized campaign's engine probe build helper for the C++ probes.
Compile the prior composite append probe with
`-DGLIFISTORE_SERIAL_APPEND_BASELINE` for its earlier signature.

    python3 probes/run_composite_append.py PRIOR CANDIDATE OUT --pairs 5
    python3 probes/run_packed_catalog_parallel.py PRIOR CANDIDATE OUT --pairs 5 --scratch SCRATCH
    python3 probes/run_packed_catalog_parallel.py PRIOR CANDIDATE REPEAT --pairs 7 --scratch SCRATCH --shape large --phase file
    python3 probes/run_nullable_count.py PRIOR CANDIDATE OUT --pairs 5
    python3 probes/run_write_preparation.py PRIOR CANDIDATE OUT --pairs 5

[Composite candidate patch](../composite-primary-key-local-2026-12-06/composite-candidate.patch) ·
[Preceding working source](../native-key-permutation-local-2026-12-06/README.md) ·
[Probe build helper](../native-rationalized-rss-local-2026-12-05/probes) ·
[Candidate patch](adaptive-parallel.patch) · [Source digests](SOURCE_SHA256SUMS) ·
[Environment](environment.txt) · [Executable digests](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-adaptive-parallel-local-2026-12-06/archived-observations.md)

- [Append samples](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-adaptive-parallel-local-2026-12-06/archived-observations.md) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-adaptive-parallel-local-2026-12-06/archived-observations.md)
- [Packed codec and reopen samples](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-adaptive-parallel-local-2026-12-06/archived-observations.md) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-adaptive-parallel-local-2026-12-06/archived-observations.md)
- [Isolated large reopen samples](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-adaptive-parallel-local-2026-12-06/archived-observations.md) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-adaptive-parallel-local-2026-12-06/archived-observations.md)
- [COUNT samples](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-adaptive-parallel-local-2026-12-06/archived-observations.md) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-adaptive-parallel-local-2026-12-06/archived-observations.md)
- [Bulk mutation samples](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-adaptive-parallel-local-2026-12-06/archived-observations.md) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-adaptive-parallel-local-2026-12-06/archived-observations.md)

## Verification

Native Release and ASan/UBSan each passed 90 CTest entries. ThreadSanitizer
passed 13 concurrency entries and the separate competing writer fault.
The installed package consumer also passed.

The new oracles exercise exact ordinal output, equality across merge
boundaries, packed decode tails, first malformed and duplicate tuples,
COUNT with nullable results, work rejection after matching rows, optional
allocation failure, occupied worker-pool fallback and pinned snapshots.

[Release](release-tests.log) · [ASan/UBSan](sanitizers-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Installed consumer](installed-consumer.log)
