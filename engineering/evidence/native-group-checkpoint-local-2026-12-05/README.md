# Native grouping and checkpoint efficiency

GFS-EVID-NATIVE-GROUP-CHECKPOINT-20261205 pairs the published source with
the compact signed GROUP BY and checkpoint fill changes. The grouped scan
borrows one key per selected row, retains the same comparison and logical
budget order on the qualified native library, and shares the existing
member ordering and output path. The checkpoint loader and WAL
reconstruction allocate an exact byte store and fill it completely before
checksum, cache publication and external reads. The durable file format,
WAL sequence and checked diagnostic authority remain as specified.

## Historical observations on Apple M4

| Boundary and input | Prior | Candidate | Median paired change |
| --- | ---: | ---: | ---: |
| GROUP BY, 32,768 rows × 30 columns | 8.724 ms | 0.785 ms | -91.0% |
| GROUP BY, 32,768 rows × 2 columns | 8.541 ms | 0.776 ms | -90.9% |
| GROUP BY, 32,768 rows before nine deletes across block boundaries | 12.648 ms | 0.892 ms | -92.9% |
| GROUP BY, 16,384 distinct keys × 30 columns | 9.277 ms | 3.569 ms | -61.5% |
| GROUP BY, 32 rows × 2 columns | 11.542 µs | 7.333 µs | -40.3% |
| GROUP BY, consolidated control | 1.422 ms | 0.722 ms | -49.6% |
| GROUP BY, boxed nullable control | 9.842 ms | 9.504 ms | -3.7% |

The large verified checkpoint with a 192 MiB payload plus 17 bytes
opened in 55.185 ms versus 75.255 ms, a 26.7% reduction between
medians. Empty and 64 KiB opens are controls. The large open retains
about 197 MiB of peak process RSS in both arms. Across the grouped
fixtures the process peak after the warm queries varied by less than
1% between medians. Group memory remains proportional to the keys and
membership ordinals. Checkpoint memory retains every logical byte.

[Grouping samples](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-group-checkpoint-local-2026-12-05/grouping-raw.jsonl) · [Grouping summary](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-group-checkpoint-local-2026-12-05/grouping-summary.csv) ·
[Checkpoint samples](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-group-checkpoint-local-2026-12-05/checkpoint-raw.csv) · [Checkpoint summary](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-group-checkpoint-local-2026-12-05/checkpoint-summary.csv)

## Inputs and measurement boundaries

Both arms use Apple M4 arm64, native Release and the same benchmark source.
The prior arm is the published revision e6312ff51983f2a51aaa45bb99a2561c0e19ef1e.
Export it into two directories. Apply efficiency.patch in the candidate
directory, run shasum -c SOURCE_SHA256SUMS there, then configure both trees
with CMake, Ninja, CMAKE_BUILD_TYPE=Release and the pinned formatter. Build
glifistore_engine in both.

Build grouping_probe.cpp with build-probe.sh TREE RELEASE_BUILD PROBE in each
tree. Run python3 run_grouping.py PRIOR_PROBE CANDIDATE_PROBE RESULT_DIRECTORY --pairs 7.
The driver alternates fresh-process pairs. Inside each process, the
prepared query is warmed twice, then measured eleven times with fixture
creation, sorting expected values and digest checks outside each timing.
Each returned key and count is verified. The runner independently recomputes
the digest from generated signed keys and deleted row IDs. The wide input
has 30 columns, the narrow input has two, and the wide unique case has one
group per row. The boxed and consolidated controls exercise different
representations. The RSS samples include other live fixture owners.

Build checkpoint.cpp with build-checkpoint.sh TREE RELEASE_BUILD PROBE
in each tree. Run python3 checkpoint.py PRIOR_PROBE CANDIDATE_PROBE
RESULT_DIRECTORY. A common fixture file is written once per extent with the
prior binary. Ten alternating process pairs time only the checked open
of that file. The post-timing check examines every logical byte and
partial-page padding. The fixture directory is removed after use. This
probes ordinary verified checkpoint reopening with a warm filesystem cache.
The WAL replay route is covered by correctness and fault tests.

Results are workload and host specific. All timings in the raw files are
nanoseconds. Memory samples report bytes. Full SQL Release and ASan/UBSan,
ThreadSanitizer concurrency and competing writer fault, and an installed
CMake consumer exercise the native candidate.

[Source patch](efficiency.patch) · [Candidate input digests](SOURCE_SHA256SUMS) ·
[Environment](environment.txt) · [Executable digests](https://github.com/gipidevdor/GlifiStore/blob/8e9876b819e60b21d14537159aee1fff9e85f60c/engineering/evidence/native-group-checkpoint-local-2026-12-05/executables.sha256)

## Native verification

Release and ASan/UBSan each passed 90 CTest entries. The exact final
foundation comparison test was then run in both profiles. TSan passed
13 concurrency entries and the separate competing writer fault check.
The installed package consumer also passed.

The independent [native comparison verifier](verify-map-trace.cpp)
matched exact operand order and memberships over 42,004 cases and
3,822,303 comparisons. It can be built with the same native Release
compiler using the C++23 mode. [Trace log](map-trace.log)

The engine witnesses include signed extrema, skew, visible gaps,
consolidation, a pinned predecessor and the boxed comparator. The storage
witness reconstructs framed and unframed bytes plus a partial tail, edits
the recovered cache across a page boundary, checks an owning read and
replaces that cache with the next full commit.

[Release](release-tests.log) · [ASan/UBSan](sanitizers-tests.log) ·
[Release foundation](release-foundation-tests.log) ·
[ASan/UBSan foundation](sanitizers-foundation-tests.log) ·
[TSan](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Installed consumer](installed-consumer.log)
