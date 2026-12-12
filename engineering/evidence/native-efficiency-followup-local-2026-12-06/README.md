# Native storage and analytical efficiency follow-up

GFS-EVID-NATIVE-EFFICIENCY-FOLLOWUP-20261206 compares the published parent
`698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974` with frozen source
`34d1c27e942083af5a7c7341c21f395bdc09f690` on Apple M4 arm64. Use the
[environment](environment.log), [source digests](SOURCE_SHA256SUMS) and
[binary patch](source.patch.gz) to reconstruct the exact tree
`adb0d66a1869804ff86eaebb34ffc994acfb6bb4`. The
[verification commands](verification-commands.log) record the native profiles.

## Decisions and verified contracts

- The exclusively owned sidecar is empty at each healthy commit boundary.
  A commit writes its header directly. Established canonical root slots each
  receive a 64-byte prefix. Creation and uncertain
  peer repair write complete canonical pages. The full-page CRC, root
  publication order and four durable file barriers follow the existing
  recovery contract. The I/O witnesses count requested bytes and verify
  the two on-disk root images after degraded repair.
  [Recovery model](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/models/incremental-page-wal.md)
- The catalog decoder writes tagged BIGINTs into the destination tiles and
  settles their admitted prefix before checking the scalar rejection.
  Serial overwrite and the parallel path for fully dense bases avoid an
  initial fill pass. The mixed-schema parallel path retains its prefill after
  the isolated control showed a regression when it was removed. The decoded
  representation materializes all columns.
  [Codec model](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/models/catalog-codec-bounds.md)
- Reconsolidation bulk-copies slices of a checked dense predecessor, merges
  its bounds once and accumulates the new delta. Range jobs retain disjoint
  write ownership. The pinned-reader witness checks aggregate results on
  both the old and new generation.
  [Consolidation model](../../../docs/spec/models/consolidated-bigint-columns.md)
- A complete consecutive range of at most 16 BIGINT groups allows a bounded
  histogram of unfiltered cardinalities. The existing map fixes the first
  representative and comparison work. The bounded dense operation has its
  own scan so the packed delta retains its original lookup loop. Calibration
  and work-limit controls check the scalar continuation and rejection.
  [SELECT model](../../../docs/spec/models/borrowed-select-input.md)

## Integrated verification

| Native profile | Result |
| --- | --- |
| [Release](release-tests.log) | 91 passed |
| [AddressSanitizer and UndefinedBehaviorSanitizer](sanitizers-tests.log) | 91 passed |
| [ThreadSanitizer concurrency](races-tests.log) | 14 passed |
| [ThreadSanitizer competing writer fault](races-writer-tests.log) | 2 passed |
| [Installed package consumer](installed-consumer.log) | Passed |
| [C++23 scoped static analysis](analyze.log) | Passed |

Physical power-loss qualification remains open.
The native tests and timing controls are bounded to their recorded shapes.

## Native observations

| Workload | Prior median | Candidate median |
| --- | ---: | ---: |
| Warm `GROUP BY`, ten consolidated tables with 1 million rows each | 30.529 ms | 5.628 ms |
| Warm `GROUP BY`, ten packed deltas with 1 million rows each | 18.710 ms | 18.629 ms |
| Warm `GROUP BY`, one consolidated table with 1 million rows | 3.095 ms | 0.588 ms |
| Warm `GROUP BY`, one packed delta with 1 million rows | 1.795 ms | 1.794 ms |
| Reconsolidation, 512,000 base rows and 64 new rows, one worker | 5.280 ms | 1.253 ms |
| Reconsolidation, same shape with four workers | 2.005 ms | 0.561 ms |
| Warm dense codec, 32,771 rows and 30 columns, four workers | 0.729 ms | 0.450 ms |
| Warm dense public reopen, same shape and workers | 1.404 ms | 1.367 ms |
| Warm mixed public reopen, same dimensions and workers | 2.717 ms | 2.752 ms |

Warm timing takes the median within each process and then across processes.
The paired candidate-to-prior ratio was 0.897 for the dense four-worker codec
and 0.974 for the matching public reopen. With a mixed schema and four workers,
the warm public reopen ratio was 1.019 and the repeated-reopen peak RSS ratio
was 1.002. Peak RSS was about 26.7 MiB in both arms. The ten-table consolidated
run reached 494 MiB peak in both arms. These peaks include workload setup.

[Archived observations and summaries](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-efficiency-followup-local-2026-12-06/archive.md)

## Timing reproduction

Save the four Release archives from the parent in `WORK/baseline`. Build the
candidate's archives in `WORK/release` with the same configuration. Set
`WORK/source` to the frozen candidate checkout. Copy `probes/grouping` and
`probes/analytical-native` into `WORK`. The analytical preparation script
uses the recorded candidate commit, tree and parent on the first three lines
of `WORK/identity`.

- Run `zsh WORK/grouping/run.sh > GROUPING`. Each of four fresh-process
  pairs alternates order and checks the signed keys, counts and output
  order after each query. Controls cover gaps, wide key ranges, the packed
  delta and statement work rejection.
- Compile [the reconsolidation probe](probes/reconsolidate.cpp) with
  `/usr/bin/clang++ -std=c++23 -O3 -DNDEBUG -ISOURCE/include`, each arm's
  engine, storage, grammar and foundation archives, and `-framework CoreFoundation`.
  Run `python3 probes/run-reconsolidation.py PRIOR CANDIDATE > RECONSOLIDATION`.
  Nine fresh-process pairs per shape measure the second consolidation after
  a 64-row append with the predecessor pinned. Every process checks both
  generations against an arithmetic-series oracle. Generate medians with
  `python3 probes/summarize.py GROUPING RECONSOLIDATION SUMMARY`.
- Run `sh WORK/analytical-native/prepare.sh` and then run the native
  scale driver `python3 WORK/analytical-native/run.py` with
  `RAW consolidated --pairs 4` and `RAW_REPEAT delta --pairs 7`.
  The alternating pairs repeat the matched ten-table workload with one
  worker. The original probes check all result rows in each query.
- The [reopen commands](reopen/commands.txt) run seven fresh-process pairs at
  one and four workers, with fifteen pairs for the final mixed-schema
  population after a variable initial sample. The codec starts from the
  checked payload in memory. Public reopen measures the independently
  opened database on a retained fixture, with verification outside the clock.
  Process peak RSS includes fixture loading and the repeated observations.
