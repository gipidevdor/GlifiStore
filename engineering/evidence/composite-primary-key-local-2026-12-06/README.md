# Native unary and composite primary-key paths

GFS-EVID-COMPOSITE-PRIMARY-KEY-20261206 records primary-key equivalence
and timing on Apple M4 arm64 using the public SQL entry points. The
ordinary durable catalog owns the ordered tuple. Commit and reopen
validate the same typed identity, including DECIMAL scale, normalized
time-zone coordinates and the equivalent signs of DOUBLE zero.

The admitted ascending prefix retains constant membership storage.
Composite validation borrows key cells and uses signed row spans for
native BIGINT. A checked same-owner append validates its incoming batch
and the existing tail. A point equality with a witnessed ordered delta
and an inline tuple of direct operands finds the row by binary search.
It charges the same logical prefix and suffix as ordinary execution.
Disordered tables, longer point tuples and unrestricted expressions use
ordinary execution. The experimental unary paged path uses the ordinary
durable catalog for composites. Offline paged conversion rejects a
composite before staging a destination.

## Comparisons

Unary cases compare the exact working source from the preceding campaign
with the candidate. Composite cases compare the candidate with the same
source with two private dispatch guards enabled. Those guards send
composite append and composite point statements through ordinary
validation and execution. Both arms accept and verify the same schema,
arguments, result cells and post-statement state. The preceding engine
supports unary keys.

Each wide process begins with 8,192 rows, warms one append and measures
five appends of 96 rows. Point figures are the median of 17 checked hits
and 17 checked misses after the append phase, with the same sealed
inputs. The disordered controls prefill the same rows with their batch
order reversed. The unary BOOLEAN control uses two keys and a
single-row append. Process peak RSS includes fixture construction.
The driver alternates fresh-process arm order over five pairs.

| Composite case | Operation | Unit | Ordinary | Candidate |
| --- | --- | --- | ---: | ---: |
| BIGINT | Append 96 rows | µs | 231.375 | 3.625 |
| BIGINT | Point SELECT | µs | 72.333 | 0.854 |
| BIGINT | Point UPDATE | µs | 1,157.438 | 1.583 |
| BIGINT | Point DELETE | µs | 1,268.292 | 1.416 |
| BIGINT | Peak RSS | MiB | 7.938 | 7.609 |
| TEXT | Append 96 rows | µs | 840.333 | 22.958 |
| TEXT | Point SELECT | µs | 814.062 | 1.020 |
| TEXT | Point UPDATE | µs | 1,650.062 | 2.604 |
| TEXT | Point DELETE | µs | 1,407.083 | 2.395 |
| TEXT | Peak RSS | MiB | 9.234 | 8.562 |
| DECIMAL | Append 96 rows | µs | 878.750 | 21.875 |
| DECIMAL | Point SELECT | µs | 816.979 | 0.854 |
| DECIMAL | Point UPDATE | µs | 1,697.312 | 1.854 |
| DECIMAL | Point DELETE | µs | 1,422.812 | 1.479 |
| DECIMAL | Peak RSS | MiB | 9.266 | 8.484 |

Ratios below are candidate time or bytes divided by the matched baseline.
Each table cell summarizes the median of its individual per-type paired
ratios. The full summary preserves each type and operation.

| Case | Append | Point SELECT | Point UPDATE | Point DELETE | Peak RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| Ordered composite across all twelve types | 0.026 | 0.001 | 0.001 | 0.001 | 0.914 |
| Disordered BIGINT and TEXT composites | 0.995 | 1.008 | 0.997 | 0.995 | 1.022 |
| Wide unary controls | 1.003 | 1.032 | 1.000 | 1.000 | 1.000 |
| Two-key unary BOOLEAN control | 0.952 | 1.000 | 0.811 | 1.080 | 0.997 |

Point and append timings include SQL binding, the public API and implicit
memory commit for mutations. Native single-key controls preserve the earlier
scalar and dense BIGINT dispatch. The bounded tuple comparisons use CPU
branches and borrow existing memory. Native BIGINT decoding precedes key
validation under its existing qualified backend.

## Reproduction

Export `7e32b54bc63594e65008616d718f71e152fbe53c` into separate prior and
candidate trees. Apply the preceding campaign's `native-residency.patch`
to the prior tree and verify its `SOURCE_SHA256SUMS`. Apply this campaign's
`composite-candidate.patch` to the candidate tree and verify this campaign's
manifest. Build each native Release engine with CMake, Ninja and the pinned
formatter. Build the public probe using the rationalized campaign's
`probes/build-engine-probe.sh TREE BUILD PROBE_SOURCE BIN`.

For the ordinary control, export the same candidate source and apply
`ordinary-control.patch`. The control keeps the regular catalog encoder and
uses the same Release options and link dependencies. The recorded control
binary was linked with only the overridden `database.cpp` and `executor.cpp`
objects before the candidate archives.

    python3 probes/run_primary_key_paths.py PRIOR CANDIDATE ORDINARY_CONTROL OUT --pairs 5

[Preceding working source](../native-reopen-residency-local-2026-12-06/README.md) ·
[Probe build helper](../native-rationalized-rss-local-2026-12-05/probes) ·
[Candidate patch](composite-candidate.patch) · [Control patch](ordinary-control.patch) ·
[Source digests](SOURCE_SHA256SUMS) · [Environment](environment.txt) ·
[Executable digests](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/composite-primary-key-local-2026-12-06/archived-observations.md)

- [Paired samples](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/composite-primary-key-local-2026-12-06/archived-observations.md) · [All type and operation medians](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/composite-primary-key-local-2026-12-06/archived-observations.md)

## Verification

Native Release and ASan/UBSan each passed 90 CTest entries. ThreadSanitizer
passed 13 concurrency entries and the separate competing writer fault check
with its formatting prerequisite. The installed consumer also passed.

The new oracles cover mixed and twelve-scalar tuples, distinct repeated
components, fixed-width and boxed deltas, reversed point operands, exact
mutation effects, key edits, NULL and signed zero, pinned readers,
concurrent writer conflicts, rejected catalog descriptors and byte-exact
durable reopen. Offline import rejection preserves the source and the absent
destination. The operational model records the checked refinement and its
remaining qualifications.

[Release](release-tests.log) · [ASan/UBSan](sanitizers-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Installed consumer](installed-consumer.log)
