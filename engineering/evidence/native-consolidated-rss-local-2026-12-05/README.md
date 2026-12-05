# Consolidated catalog memory

GFS-EVID-NATIVE-CONSOLIDATED-RSS-20261205 compares revision
`c1ca723b68ca4cdd66ef6e0628f6855620498768` with the exact native Release
candidate reconstructed by [the candidate patch](candidate.patch).
Both builds use Apple M4 arm64, macOS 27.2.1, the native SDK and Apple
Clang. [Environment](environment.txt) · [Measured sources](SOURCE_SHA256SUMS)

## Historical observations

Medians of three fresh process pairs. The scale case contains 1,000,000 rows
and 30 columns across 31 databases.

| Workload and boundary | Prior | Candidate | Change |
| --- | ---: | ---: | ---: |
| Scale, file, process peak RSS | 2,719.03 MiB | 1,697.69 MiB | -37.6% |
| Scale, file, fresh reopen RSS | 1,191.92 MiB | 529.02 MiB | -55.6% |
| Scale, file, live heap after consolidation | 1,407.86 MiB | 522.17 MiB | -62.9% |
| Scale, file, UPDATE and rollback | 39.17 ms | 29.49 ms | -24.7% |
| Scale, file, filtered SUM at warm state | 118.80 ms | 113.83 ms | -4.2% |
| Scale, file, grouped COUNT at warm state | 53.27 ms | 19.53 ms | -63.3% |
| Scale, memory, process peak RSS | 1,958.48 MiB | 1,262.72 MiB | -35.5% |
| 33,000 rows × 30, file, process peak RSS | 136.05 MiB | 70.78 MiB | -48.0% |
| 1,000 rows × 3, memory, process peak RSS | 6.72 MiB | 6.55 MiB | -2.6% |
| Scale, file, delta-only control peak RSS | 1,257.55 MiB | 1,257.47 MiB | 0.0% |

Consolidation uses native signed arrays for non-key NOT NULL BIGINT, preserves
stable primary-key and generic cell borrows, and allocates an exact-size encoded
buffer when a pinned ordinary catalog supplies its extent. UPDATE with a
column base and ordinary DELETE build their private successors directly in
the final delta blocks. A single dense group key compares signed cells directly
and dense SUM reads its original member sequence with checked prefix arithmetic.
The catalog byte format and publication transitions
remain the same.

## Observation boundaries

Run three alternating fresh-process pairs per shape. Each build process
loads and verifies the same deterministic fixture, executes the six queries
with exact checks, modifies one row and rolls back, then reopens durable
files. The one-million-row shapes keep 31 independent databases in the process.
Fresh reopen launches another process against those same files and checks the
count and point result. The filesystem cache remains that of the session.

Current RSS is the Mach resident size. Process peak is the Darwin high-water
mark. Live and reserved heap are the sums of native malloc zones. A sample at
`owners_destroyed` follows scope exit of the database handles and fixture.
Operating-system and allocator residency may outlast those objects. Warm
query times are medians of five repetitions within each process, then
medians across the three processes per revision. The measurements cover
these shapes and scheduling conditions. [Raw observations](https://github.com/gipidevdor/GlifiStore/blob/e6312ff51983f2a51aaa45bb99a2561c0e19ef1e/engineering/evidence/native-consolidated-rss-local-2026-12-05/raw.jsonl) ·
[Summary](https://github.com/gipidevdor/GlifiStore/blob/e6312ff51983f2a51aaa45bb99a2561c0e19ef1e/engineering/evidence/native-consolidated-rss-local-2026-12-05/summary.csv)

## Reproduction

Export the stated revision into two private source directories. Apply
`candidate.patch` only to the candidate source. Verify the candidate
digests from that directory. Apply `probe.patch` to a separate copy of the
prior source to recover the common probe file.

Configure native Release builds with the pinned formatter and build
`glifistore_engine` for both. Compile the recovered probe once per build
with `/usr/bin/c++ -std=c++23 -O3 -DNDEBUG`, including `src`, `include`
and `benchmarks` from that source tree and the external reference headers.
Link that build's engine, storage, grammar and foundation archives, the
CoreFoundation framework and the same reference library recorded by the
[scale campaign](../native-reference-scale-local-2026-12-05/environment.json).
The probe uses the native engine in both arms. Run
`python3 run.py PRIOR_PROBE CANDIDATE_PROBE RESULT_DIR --scratch SCRATCH_DIR`.
Both directories must be writable and the driver creates the result directory.
[Probe patch](probe.patch) · [Driver](run.py) · [Measured binaries](https://github.com/gipidevdor/GlifiStore/blob/e6312ff51983f2a51aaa45bb99a2561c0e19ef1e/engineering/evidence/native-consolidated-rss-local-2026-12-05/executables.sha256)

The native profiles use the patched baseline source with both reference-enabled
test options for Release and ASan/UBSan. The separate ThreadSanitizer build
runs the concurrency label and the writer fault test. The tests cover
canonical bytes and error ordering, pinned generations, disjoint consolidation
ranges, and wide updates and deletes under an allocation cap.
[Release](release-tests.log) · [ASan/UBSan](sanitizers-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log)
