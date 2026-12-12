# Native engine efficiency iteration

GFS-EVID-NATIVE-ENGINE-ITERATION-20261205 compares the preceding native
candidate after its grouping and checkpoint optimizations with this
iteration's four refinements.

- Filtered global aggregates collect one group directly. The admitted BIGINT
  scan borrows native blocks and can keep a selected prefix implicit while
  preserving the WHERE budget and aggregate order.
- A large nonordered key index shares its ordinal permutation across point
  removals. Each owner keeps a bounded deletion mask. Live physical key
  borrows require a matching original extent, and a short clean permutation
  retains bounded remapping.
- Apple ARM64 decodes complete four-cell BIGINT tiles with NEON. The canonical
  scalar path handles short tails and locates the first different tag.
- A checked equal-extent successor with few dirty pages folds their CRC
  differences into the verified old checksum. The dense and growth paths
  retain complete CRC and existing WAL and publication order.

## Historical native paired observations

The figures are process medians and the changes are medians of paired
ratios. The query fixture uses one worker. The performance scope is the
listed workload on Apple M4 with the native compiler and SDK.

| Workload | Prior | Candidate | Median paired change |
| --- | ---: | ---: | ---: |
| Filtered SUM and COUNT, 32,768 rows × 30 | 3.788 ms | 0.231 ms | -93.9% |
| Filtered SUM and COUNT, contiguous prefix | 4.018 ms | 0.143 ms | -96.4% |
| Filtered SUM and COUNT, nine gaps | 4.080 ms | 0.275 ms | -93.3% |
| Filtered SUM and COUNT, boxed fallback | 4.690 ms | 4.491 ms | -5.3% |
| Catalog decode, 32,768 rows × 30 | 0.933 ms | 0.674 ms | -27.7% |
| Catalog decode, 65,536 rows × 2 | 0.325 ms | 0.286 ms | -12.9% |
| Catalog decode, late malformed tag | 1.057 ms | 0.795 ms | -24.7% |
| 16 staged DELETEs, 90,000 permuted keys | 307.209 µs | 23.292 µs | -92.4% |
| Peak RSS, 16 pinned predecessors | 17.750 MiB | 12.406 MiB | -30.2% |
| 32 point hits and misses after 16 DELETEs | 27.875 µs | 28.959 µs | +3.4% |
| 16 staged DELETEs, 128 permuted keys | 13.125 µs | 13.833 µs | +3.2% |
| 16 staged DELETEs, 1,024 permuted keys | 17.333 µs | 16.709 µs | -3.6% |
| 16 staged DELETEs, 90,000 ordered keys | 13.500 µs | 13.625 µs | +0.9% |
| 128 MiB identical commit | 36.769 ms | 29.058 ms | -26.2% |
| 128 MiB commit changing one partial page | 35.970 ms | 25.723 ms | -28.0% |
| 8 MiB all-pages-changed commit | 28.176 ms | 26.498 ms | -6.2% |

[Aggregate samples](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-engine-iteration-local-2026-12-05/aggregate-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-engine-iteration-local-2026-12-05/aggregate-summary.csv)

[Catalog decode samples](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-engine-iteration-local-2026-12-05/decode-raw.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-engine-iteration-local-2026-12-05/decode-summary.csv)

[Deletion samples](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-engine-iteration-local-2026-12-05/delete-raw.jsonl) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-engine-iteration-local-2026-12-05/delete-summary.csv)

[Durable commit samples](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-engine-iteration-local-2026-12-05/sparse-commit-raw.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-engine-iteration-local-2026-12-05/sparse-commit-summary.csv)

Historical executable fingerprints are available in the original revision.

[Aggregate](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-engine-iteration-local-2026-12-05/aggregate-executables.sha256) · [Decode](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-engine-iteration-local-2026-12-05/decode-executables.sha256) · [Delete](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-engine-iteration-local-2026-12-05/delete-executables.sha256) · [Sparse-Commit](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-engine-iteration-local-2026-12-05/sparse-commit-executables.sha256)

## Inputs and replay

Both arms use native Apple M4 Release builds. Export revision
e6312ff51983f2a51aaa45bb99a2561c0e19ef1e twice and apply the source patch
of the [preceding grouping and checkpoint iteration](../native-group-checkpoint-local-2026-12-05/README.md)
in both trees. Apply iteration.patch in the candidate tree. Verify the
preceding digest list in the prior tree and this directory's
SOURCE_SHA256SUMS in the candidate. Configure each tree using native CMake,
Ninja, the pinned formatter, CMAKE_BUILD_TYPE=Release and
BUILD_TESTING=OFF. Build glifistore_engine in both.

Build the catalog_decode.cpp, packed_aggregate_probe.cpp and
permuted_delete.cpp probes with
sh build-engine-probe.sh TREE RELEASE_BUILD PROBE_SOURCE OUTPUT_PROBE.
Build sparse_commit.cpp for each arm with
sh build-sparse-commit.sh TREE RELEASE_BUILD OUTPUT_PROBE.
Run the corresponding pair driver for each probe in an otherwise idle
session.

    python3 run_catalog_decode.py PRIOR_PROBE CANDIDATE_PROBE RESULT_DIRECTORY
    python3 run_engine_probes.py aggregate PRIOR_PROBE CANDIDATE_PROBE RESULT_DIRECTORY
    python3 run_engine_probes.py delete PRIOR_PROBE CANDIDATE_PROBE RESULT_DIRECTORY
    python3 run_sparse_commit.py PRIOR_PROBE CANDIDATE_PROBE RESULT_DIRECTORY --scratch SCRATCH_DIRECTORY --pairs 7

Every driver alternates seven fresh-process pairs. The catalog probe times
decode, excluding fixture construction, byte re-encoding and verification
of all cells or the exact malformed-tag error. The SQL aggregate probe
times a warm query with independent checked SUM and COUNT outcomes.
The deletion probe times 16 staged DELETE statements with transaction
opening and rollback outside timing. It also measures checked point hits
and misses after the 16th publication, and samples RSS before and after
pinning every predecessor. The file probe clones the same APFS fixture for
each arm and times commit_owned including synchronization. It checks every
logical byte and padding after a separate reopen in the same process.
All datasets and temporary files are bounded.

Reported time columns use nanoseconds and memory columns use bytes. The paired
ratio is the median of candidate divided by prior within each process pair.
Process RSS and disk timing include the effect of this host and these fixtures.
The native codec path additionally passes the catalog tests with its scalar
backend explicitly selected at compile time. This covers the portable path
on the same native host.

[Source patch](iteration.patch) · [Candidate source digests](SOURCE_SHA256SUMS) ·
[Native environment](environment.txt)

## Verification

The native final-source runs passed all 90 Release and all 90 ASan/UBSan
CTest entries. ThreadSanitizer passed 13 concurrency entries and the
separate competing writer fault check. The installed package consumer also
passed. The scalar catalog suite was built on the same host with the native
NEON feature macro undefined for the codec implementation.

[Release](release-tests.log) · [ASan/UBSan](sanitizers-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Scalar catalog](portable-catalog-tests.log) · [Installed package](installed-consumer.log)
