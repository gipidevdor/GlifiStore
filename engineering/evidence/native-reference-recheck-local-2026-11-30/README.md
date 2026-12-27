# Repeated native comparison with the reference engine

GlifiStore source `6b60cf52dea28c5f0b128440863ba8fa62e6517a`.
The reference library is version 3.54.1 with the same source ID, compile
options and readback settings as the previous campaign. Both engines ran
on Apple M4 arm64, macOS 27.2.1 (26B131) and APFS. GlifiStore used one
worker in a native Release build with `-O3 -DNDEBUG`.
[Environment](environment.log) · [Measured source hashes](SOURCE_SHA256SUMS)

The campaign repeats seven fixtures with nine pairs each. Exact result
checks passed for 126 engine samples. All 19 timing summaries were
recomputed from the raw observations. For file fixtures, the comparator
also verifies every expected result after reopen and checks WAL retirement.
The experimental adapter verifies that its fixture uses paged storage.
[Raw observations](https://github.com/gipidevdor/GlifiStore/blob/af0d1fec6478f5060110a758b9dbb62a63622e45/engineering/evidence/native-reference-recheck-local-2026-11-30/comparison.jsonl) · [Validated summary](https://github.com/gipidevdor/GlifiStore/blob/af0d1fec6478f5060110a758b9dbb62a63622e45/engineering/evidence/native-reference-recheck-local-2026-11-30/performance-summary.json) ·
[Earlier comparison](../native-reference-paired-local-2026-11-30/README.md)

## Bulk and aggregate at 50,000 rows

| Workload | GlifiStore median | Reference median |
| --- | ---: | ---: |
| Bulk insert, memory | 24.593 ms | 13.563 ms |
| Bulk insert, file | 42.010 ms | 28.916 ms |
| Aggregate, memory | 1.611 ms | 2.340 ms |
| Aggregate, file | 1.558 ms | 2.312 ms |

The aggregate reads the whole table and returns a count and two sums.
The file aggregate reference-to-GlifiStore ratio was 1.484 in this run
and 1.479 in the prior campaign. For file bulk insert the ratio was
0.688 and 0.684 respectively. File inserts include the reference
checkpoint and GlifiStore's normal WAL retirement.

## Point UPDATE on file

Medians cover transaction begin and UPDATE execution in the first two
columns of timings. The last two columns include each engine's commit
through WAL retirement, including the separately timed reference
checkpoint in the per-sample total.

| Rows and GlifiStore storage | GlifiStore begin + UPDATE | Reference begin + UPDATE | GlifiStore commit through retirement | Reference commit through retirement |
| --- | ---: | ---: | ---: | ---: |
| 512, default v2 | 32.250 µs | 51.083 µs | 15.947 ms | 10.942 ms |
| 1,000, default v2 | 36.500 µs | 46.292 µs | 14.981 ms | 10.986 ms |
| 50,000, default v2 | 35.792 µs | 13.583 µs | 14.901 ms | 11.019 ms |
| 100,000, default v2 | 46.125 µs | 23.083 µs | 15.010 ms | 11.042 ms |
| 512, experimental paged v2 | 147.708 µs | 29.875 µs | 14.798 ms | 10.977 ms |

Begin and UPDATE show wider sample variation. At 50,000 rows the
observed ranges were 27.583–97.875 µs for GlifiStore and 10.833–34.209 µs
for the reference. On the experimental paged fixture both medians
increased from the previous session. Commit through retirement on the
default 50,000-row fixture was 14.980 versus 10.966 ms in that session.
[Validated distributions](https://github.com/gipidevdor/GlifiStore/blob/af0d1fec6478f5060110a758b9dbb62a63622e45/engineering/evidence/native-reference-recheck-local-2026-11-30/performance-summary.json)

## Verification and reproduction

The three comparator smoke tests and the mandatory format check passed.
The stock comparator source and temporary paged adapter match the
previous campaign. Only the driver source was adapted for the paged
fixture. It links the exact same measured Release libraries.
[Comparison checks](comparison-tests.log) · [Commands](reproduction.txt) ·
[Stock compile database](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-reference-recheck-local-2026-11-30/compile-commands.json) · [Paged commands](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-reference-recheck-local-2026-11-30/paged-compile-commands.json) ·
[Paged build record](paged-build.log) · [Comparison contract](../../../docs/development/reference-comparison.md)
