# Native append, range and reopen measurements

GFS-EVID-NATIVE-APPEND-RANGES-REOPEN-20261205 compared revision
`75921210afc332481c7781d1dc782163900d274a` with the measured patch in
native Release on Apple M4 arm64, macOS 27.2.1, SDK 27.2 and Apple Clang 21.
[Host](environment.log) · [Measured source](SOURCE_SHA256SUMS) ·
[Patch](source.patch) · [Archived campaign](https://github.com/gipidevdor/GlifiStore/tree/e01957ee387378040ed561adf8fd346290f8fde8/engineering/evidence/native-append-ranges-reopen-local-2026-12-05)

## Archived warm SQL reads

Seven serial matched pairs at each of 1,000 and 100,000 rows rotate the prior
and candidate builds. The reference reports fresh and reused statements on
the same input. Result digests agree for column labels, row shape, types and
values. One participant executes each workload. Measurements exclude setup.

| In-memory query, 100,000 rows | Prior | Candidate | Reference with reuse |
| --- | ---: | ---: | ---: |
| Conditional projection with ordered 16-row window | 29.371 ms | 0.982 ms | 2.796 ms |
| Calendar range on TEXT | 34.694 ms | 4.079 ms | 7.353 ms |
| Primary-key point hit | 286 ns | 272 ns | 404 ns |
| TEXT equality count | 1.134 ms | 1.186 ms | 3.849 ms |

The 100,000-row fixture had median whole-process peaks of 42.484 MiB before,
42.578 MiB after and 23.438 MiB for the reference. The TEXT equality control
rose by 4.6% at 100,000 rows. The benchmark includes other read shapes in
each process, so the high-water mark cannot identify the cost of a single query.
[Measurements](https://github.com/gipidevdor/GlifiStore/blob/e01957ee387378040ed561adf8fd346290f8fde8/engineering/evidence/native-append-ranges-reopen-local-2026-12-05/ranges/select-range-pairs.jsonl) ·
[Summary](https://github.com/gipidevdor/GlifiStore/blob/e01957ee387378040ed561adf8fd346290f8fde8/engineering/evidence/native-append-ranges-reopen-local-2026-12-05/ranges/select-range-summary.txt) · [Build and run](ranges/select-range-commands.json)

## Archived append preparation and rollback

Each scenario runs in eleven serial AB/BA process pairs. Both builds seed
ordered BIGINT keys and deterministic payloads before timing. The measured
interval includes beginning a transaction and preparing the listed
statements. After measuring the staging high-water mark, the probe checks
all private rows and values. It times rollback separately and verifies each
published row against the original fixture.

| In-memory staging | Prior | Candidate |
| --- | ---: | ---: |
| Append 1 row after 17 | 6.208 µs | 3.833 µs |
| Append 256 rows after 1,000 | 155.208 µs | 61.333 µs |
| Append 1 row after 90,000 | 4.177 ms | 4.250 µs |
| Append 4,096 rows after 90,000 | 5.970 ms | 1.110 ms |
| Keyed DELETE, UPDATE and one append after 90,000 | 22.500 µs | 25.083 µs |

For the 4,096-row append, the median setup-and-staging high-water mark fell
by 112 KiB. At 90,000 rows, mixed rollback rose from 4.375 to 6.959 µs.
The workload is in memory and issues no durable commit.
[Measurements](https://github.com/gipidevdor/GlifiStore/blob/e01957ee387378040ed561adf8fd346290f8fde8/engineering/evidence/native-append-ranges-reopen-local-2026-12-05/append/append.jsonl) · [Medians by phase](https://github.com/gipidevdor/GlifiStore/blob/e01957ee387378040ed561adf8fd346290f8fde8/engineering/evidence/native-append-ranges-reopen-local-2026-12-05/append/append.csv)

For reproduction, configure native Release builds of the prior revision and
the candidate. Link [the append probe](append/append-probe.cpp) twice using
`xcrun clang++ -O3 -std=c++23`, the project include directory, the static
engine, grammar, storage and foundation libraries, and
`-framework CoreFoundation`. Run
`python3 append/run-append.py PRIOR_BINARY CANDIDATE_BINARY NEW_OUTPUT_DIRECTORY`
from this directory. The [binary identities](append/binaries.sha256) record
the timed builds.

## Archived catalog decoder

The isolated codec probe reads the same bytes and validates every decoded
value, key witness and row layout. Ten alternating process pairs per
population retain twenty observations per process. For 100,000 ordered
rows, median decode fell from 582.479 to 317.541 µs with the key in the
first column and from 582.854 to 318.209 µs with the key in the second.
The 63-row control moved from 3.834 to 3.917 µs. A late inversion at
100,000 rows moved from 2267.229 to 1990.875 µs. These measures isolate
decoding within the reopen path. No file read or recovery is timed.
[Measurements](https://github.com/gipidevdor/GlifiStore/blob/e01957ee387378040ed561adf8fd346290f8fde8/engineering/evidence/native-append-ranges-reopen-local-2026-12-05/reopen/samples.jsonl) · [Medians](https://github.com/gipidevdor/GlifiStore/blob/e01957ee387378040ed561adf8fd346290f8fde8/engineering/evidence/native-append-ranges-reopen-local-2026-12-05/reopen/summary.csv) ·
[Reproduction](reopen/reproduce-pair-codec.sh) · [Isolated source patch](reopen/codec-measured-source.patch)

The selected paths remove repeated expression visits, whole-prefix
validation, or redundant cell initialization on the CPU. The normal engine
uses those paths under their checked guards. GPU preparation and dispatch
were outside these workloads. The correctness results exercise CPU control
paths and the separate opt-in Metal kernels.

## Native correctness

The catalog cases include partial blocks, malformed values, key inversion,
duplicate precedence and future appends. New statements cover signed bounds,
binary TEXT and NULL semantics, work-limit precedence, checked append
fallback and pinned row ownership. The integrated Release suite used the
measured objects. Rebuilding after tightening the callback concept produced
identical Release objects for the catalog decoder, transaction and executor.

Release and ASan/UBSan each passed 80 tests. TSan passed 12 tests in
the concurrency profile. The targeted concurrent writer fault check passed
with its format prerequisite. All three opt-in Metal kernel tests passed
with their format prerequisite.
[Release](release-tests.log) · [ASan/UBSan](sanitizer-tests.log) ·
[TSan](tsan-tests.log) · [Writer fault](tsan-writer-tests.log) · [Metal](metal-tests.log) ·
[Artifact checksums](SHA256SUMS)
