# Reusing checked work across the engine

GFS-EVID-NATIVE-PASS-REUSE-20261205 covers native C++23 execution, storage,
concurrency, the CLI and publication checks. The captured starting checkout
builds on `c1ca723b68ca4cdd66ef6e0628f6855620498768`. The two patches identify
the exact measured native inputs, including the earlier work already present
at capture. Both were replayed and checked against their manifests.
[Captured baseline](baseline.patch) · [Candidate](candidate.patch) ·
[Prior digests](PRIOR_SOURCE_SHA256SUMS) · [Candidate digests](SOURCE_SHA256SUMS)

## Work removed

- A checked working catalog retains its remaining global cell allowance across
  admitted consecutive inserts and reuses the already resolved writable table.
  A successful write outside this append path clears that fact. The first admission, checked
  fallback and rebased publication retain their own bound checks.
- Consolidation selects its tables once and reuses the pinned ordinary or
  memory catalog extent on same-generation publication. File emission and
  rebased publication retain their full checks. Immutable publication retains
  at most one post-exchange hazard scan, using the spare retirement slot reserved
  by the previous publisher boundary.
- The SQL binder records aggregate presence during the binding visit.
  A named-table expression subquery retains bound data until first demand.
  Compact ordered windows share admission, key collection, charged sorting
  and output construction. A one-key window reads one sort cell per row.
- A private paged catalog admits keys in encounter order and emits the
  canonical leaf once. Its ordered input costs linear leaf work, and inversion
  uses bounded ordered membership with logarithmic insertion. The shared
  v3 wire helpers use each role's already admitted offsets and widths.
- The CLI starts with a 4 KiB input buffer and promotes on demand. The
  documentation gate enumerates each directory once and retains the global
  diagnostic order.

A textual scan covered 190 native and tooling files under `src`,
`include`, `cli`, `cmake`, `scripts`, `tools` and `benchmarks`.
It normalized whitespace, skipped blank and ordinary comment lines and
checked identical windows of 14 lines with at least 300 characters. The two
repeated regions it surfaced were the compact ordering paths and paged wire
helpers. The final scan found zero matching windows at that threshold.

## Historical Apple M4 observations

| Workload | Prior | Candidate | Median paired speedup |
| --- | ---: | ---: | ---: |
| Consecutive INSERT, 128 tables | 19.099 ms | 4.112 ms | 4.627× |
| Consecutive INSERT, one table | 3.375 ms | 3.402 ms | 0.985× |
| Consolidation, 32,768 dense rows × 24 | 4.587 ms | 4.383 ms | 1.033× |
| Consolidation, 32,768 nullable rows × 24 | 19.527 ms | 14.674 ms | 1.327× |
| Consolidation, 64 dense rows × 24 | 21.000 µs | 10.666 µs | 1.836× |

The engine probe runs five alternating fresh process pairs per case. Appends
time 32,767 successive checked statements after one private write, with one
or 128 catalog tables. Consolidation runs with one participant on 24-column
fixtures and times the operation with a pinned snapshot. Ordinary nullable
columns force the boxed representation. Setup, commits outside the timed API
and oracle checks are outside the timed region. The probe checks every
returned row's ordinal and selected value and the pinned count.
[Engine samples](https://github.com/gipidevdor/GlifiStore/blob/e6312ff51983f2a51aaa45bb99a2561c0e19ef1e/engineering/evidence/native-pass-reuse-local-2026-12-05/core-raw.csv) · [Engine summary](https://github.com/gipidevdor/GlifiStore/blob/e6312ff51983f2a51aaa45bb99a2561c0e19ef1e/engineering/evidence/native-pass-reuse-local-2026-12-05/core-summary.csv)

The CLI probe uses the published revision's same four Release libraries in
both arms and compares the executable built from its stock CLI with the
candidate CLI. The prior and candidate CLI source SHA-256 values are
`246cdda423ba9883a5fb89e9efae4eac376ba1a6c5783100e1798265c2d67380` and
`d71afa58faeadc01cb57bf9136ee9a9a71fb489d84a64b73f86fb570e3b994ff`.
Thirty alternating process pairs per case verify exact output and exit
status. Median peak RSS drops by 1,040 KiB on quit and short SQL. At the
1 MiB CRLF boundary it increases by 32 KiB.
[CLI samples](https://github.com/gipidevdor/GlifiStore/blob/e6312ff51983f2a51aaa45bb99a2561c0e19ef1e/engineering/evidence/native-pass-reuse-local-2026-12-05/cli-observations.jsonl) · [CLI summary](https://github.com/gipidevdor/GlifiStore/blob/e6312ff51983f2a51aaa45bb99a2561c0e19ef1e/engineering/evidence/native-pass-reuse-local-2026-12-05/cli-summary.txt)

## Replay and native checks

Export the stated revision twice. Apply `baseline.patch` to both trees and
`candidate.patch` to the candidate tree. Verify the associated source
manifests. Build `glifistore_engine` in each native Release tree with the
pinned formatter and Ninja. Compile [the engine probe](probe.cpp) with
`/usr/bin/c++ -std=c++23 -O3 -DNDEBUG`, using each tree's `include` and
`src`, and link its engine, storage, grammar and foundation archives plus
the CoreFoundation framework. Run
`python3 run.py PRIOR_PROBE CANDIDATE_PROBE RESULT_DIRECTORY`.
The [CLI driver](measure_cli.py) takes a private directory containing its
`prior` and `candidate` executables with the same Release archive inputs.

The integrated native build uses the captured candidate source and the
reference test options in Release and ASan/UBSan. ThreadSanitizer runs the
concurrency label and the separate competing writer fault.
The paged leaf test compares bytes against incremental insertion, including
the inversion and duplicate precedence witnesses. The docs gate covers
hidden files and deterministic first diagnostics.
[Environment](environment.txt) · [Release](release-tests.log) ·
[ASan/UBSan](sanitizers-tests.log) · [ThreadSanitizer](races-tests.log) ·
[Writer fault](races-writer-tests.log) · [Installed package](installed-consumer.log)
