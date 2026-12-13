# Paired native comparison of bulk and point workloads

The measured GlifiStore source is `0d7c5285f4c79ed12c1c2216e08e3dd48d54d3a6`.
The independent reference library version is 3.54.1. Both ran on Apple M4,
arm64, macOS 27.2.1 (26B131), APFS, using native Release
`-O3 -DNDEBUG` and one GlifiStore worker.

The campaign has nine pairs per fixture and 126 verified engine samples.
The standard fixtures use the published comparator and default v2 catalog.
The separate 512-row fixture uses experimental v2 paged BIGINT storage.
Its adapter checks the actual catalog magic before and after the timed UPDATE.
File samples verify values after closing and reopening both databases.
[Comparison contract](../../../docs/development/reference-comparison.md) · [Raw JSON Lines](https://github.com/gipidevdor/GlifiStore/blob/1f7968ffb8094be8cede1e7c5733d68aa57165f8/engineering/evidence/native-reference-paired-local-2026-11-30/comparison.jsonl) · [Validated summary](https://github.com/gipidevdor/GlifiStore/blob/1f7968ffb8094be8cede1e7c5733d68aa57165f8/engineering/evidence/native-reference-paired-local-2026-11-30/performance-summary.json)

The two measured result files remain in the immutable publication linked above.

## Medians on the default path

| Workload at 50,000 rows | GlifiStore | Reference engine |
| --- | ---: | ---: |
| Bulk insert in memory | 24.322 ms | 13.448 ms |
| Bulk insert on file | 40.877 ms | 27.966 ms |
| File aggregate with COUNT and two SUM expressions | 1.550 ms | 2.293 ms |
| Prepare one point UPDATE | 24.917 µs | 21.667 µs |
| Commit the point UPDATE through WAL retirement | 14.980 ms | 10.966 ms |

The median GlifiStore point commit was 14.995 ms at 1,000 rows and
14.972 ms at 100,000 rows. The corresponding reference medians were
11.047 and 11.035 ms. These observations cover this fixed-width point
workload and these bounds.

## Experimental paged point fixture

| Workload at 512 rows | GlifiStore paged | Reference engine |
| --- | ---: | ---: |
| Prepare one point UPDATE | 87.292 µs | 8.542 µs |
| Commit the point UPDATE through WAL retirement | 13.889 ms | 11.074 ms |

The paged probe opts in for GlifiStore and adds its `STORAGE ROW` clause.
Both engines use the same logical schema, values, bound UPDATE and
result checks. The probe leaves the reference schema and protocol intact.

## Reproduction and scope

Use a disposable source checkout of the measured revision and follow the
comparison guide to configure the independent reference library. The
reconstructed compile manifest records the native Release commands for that
configuration. Run the stock executable with these bounded case groups.

- Bulk, 50,000 rows with nine samples, once in `memory` and once in `file`.
- Point UPDATE, 512, 1,000, 50,000 and 100,000 rows with nine samples per
  case in `file`, using `--workload point-update`.
- Experimental paged point UPDATE, 512 rows with nine samples in `file`,
  using the same point flags after applying the bundled adapter and rebuilding.

Pass `--directory` with an owned scratch parent in file mode. Use the
documented output phases. File tests request full synchronization. The
reference uses WAL, FULL synchronous, fullfsync and checkpoint_fullfsync,
with its automatic checkpoint disabled. Commit comparisons include its
explicit checkpoint and GlifiStore's inclusive commit. Setup, reopen and
correctness checks occur outside the timed intervals. Both engines share
the same measurement process, so the campaign does not attribute peak
RSS separately. The bounded fixtures leave broader SQL performance,
capacity and physical durability qualification open.

- [Measured source hashes](SOURCE_SHA256SUMS)
- [Reconstructed compile commands](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-reference-paired-local-2026-11-30/compile-commands-reconstructed.json)
- [Paged adapter patch](paged-probe.patch)
- [Replay and verification log](verification.log)
