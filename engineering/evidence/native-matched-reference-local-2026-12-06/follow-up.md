# INSERT, synchronization and analytical controls

These controls use the same published GlifiStore source `5c23115` as the
[matched native campaign](README.md). Their timing populations are separate.

## What the batch INSERT times

The 100,000-row prepared-INSERT control generates the SQL text and both
integer parameters per row before measurement. Both engines execute the
same **782 multi-row INSERT statements** inside one transaction. There are
781 batches of 128 rows and one tail of 32. GlifiStore calls the public
transaction SQL API for each batch and checks affected rows. The reference
reuse control prepares one statement per batch shape inside the timed
transaction, binds every parameter, steps and resets each batch, and
finalizes before the commit. The oracle checks the count and sums, then
every row's ID and value outside the interval.

At 100,000 rows the measured median is 0.740 ms for GlifiStore, 10.225 ms
for reference reuse and 27.078 ms for fresh reference preparation. The
derived 7.4 ns per row is an amortized estimate for this prepared-input,
in-memory transaction. The workload excludes data generation, schema
setup, result verification and durable I/O. [Retained observations](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/writes/prepared-insert-summary.csv) · [Stock batch model](../../../docs/spec/models/reference-comparison.md) · [Prepared control](../native-reference-complete-local-2026-12-01/prepared/prepared-insert.cpp)

## What the durable commit requests

The [native diagnostic](sync/verification.md) observed four successful
`F_FULLFSYNC` calls during each primary-key UPDATE and DELETE commit in a
fresh 100,000-row fixture, with no interrupted attempts. Their order was
WAL with redo, main file after the first root, main file after the peer
root, then WAL after truncation. The first WAL sync saw one 16 KiB after-image
for UPDATE and 110 for DELETE. The probe checked affected rows and complete
file contents after reopen. Its [raw trace](sync/fullsync.jsonl) describes
the number and ordering of calls. Inclusive latency comes from the
separate stock and page-size timing runs.

The two root publications have a defined recovery order. A proposal to
remove or combine barriers requires the [durability contract](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/adr/0017-v2-main-sync-coalescing.md)
and recovery witnesses to account for every permitted failure.

## Page size and key definition

The file UPDATE fixture uses `id INTEGER PRIMARY KEY NOT NULL` and
`value BIGINT NOT NULL` on both engines, with no separately declared
secondary index. It updates the same key and fixed-width value. The
reference's logical primary key uses its row identifier. The native
engines retain their own storage and lookup implementations.

The [page-size control](page-size/README.md) verified 144 pairs, with
18 per backend cohort for each workload, row count and page size. It
changes the requested reference page size before WAL and schema admission.
Configuration readback checks both sizes with the same cache target
of 2,000 KiB and the existing full-sync settings.

| Median at 100,000 rows | GlifiStore, 16 KiB cohort | Reference, 4 KiB | Reference, 16 KiB |
| --- | ---: | ---: | ---: |
| Bulk INSERT through WAL retirement | 17.97 ms | 46.10 ms | 42.04 ms |
| Point UPDATE commit through WAL retirement | 15.00 ms | 11.02 ms | 11.48 ms |
| Reference COMMIT before separate checkpoint | Inclusive | 7.92 ms | 7.87 ms |

The paired 4 KiB to 16 KiB ratio for the reference's point commit with
checkpoint is 0.999. The 16 KiB cohort still shows a median gap of 3.52 ms
to GlifiStore. The reference's logical WAL before checkpoint grows from
4,152 to 16,440 bytes. [Raw pairs](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/page-size/page-size-raw.jsonl.gz) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/page-size/page-size-summary.csv)

## Readiness and retained memory on file

The prior wide-file peak RSS spans the whole process, including load, SQL
and reopening. The live v2 open path recovers the checkpoint and decodes
the catalog before publishing the database handle. The encoded cache and
the materialized SQL catalog have separate lifetimes. Dropping the encoded
cache can reduce retained memory while the materialized catalog still
serves SQL. [Live architecture](../../../docs/architecture.md) · [Open implementation](../../../src/core/database.cpp)

## In-memory analysis with the columnar reference

The four profiles use identical unindexed relations of three non-null BIGINTs
and one participant. The [worker readback](analytical/worker-config.log)
checks the exact linked library paths. GlifiStore uses `max_workers=1`.
The 10,000,000-row inputs use ten tables of 1,000,000 rows in one catalog
per engine. A single-table workload uses at most 1,000,000 rows. The client
issues the same SQL per table and folds the materialized results into the
same aggregate, inside the timed interval. Each part and the total are checked
against the fixture formula outside timing.

| Warm median | GlifiStore delta | GlifiStore consolidated | Row reference | Columnar reference |
| --- | ---: | ---: | ---: | ---: |
| Filtered SUM, 100,000 rows | 0.115 ms | 0.104 ms | 2.989 ms | 0.202 ms |
| Filtered SUM, 1,000,000 rows | 1.227 ms | 1.044 ms | 30.484 ms | 1.234 ms |
| Filtered COUNT, 10,000,000 rows | 34.46 ms | 3.76 ms | 269.28 ms | 9.11 ms |
| Filtered SUM, 10,000,000 rows | 14.03 ms | 10.49 ms | 328.15 ms | 12.48 ms |
| Ordered GROUP BY, eight groups, 10,000,000 rows | 18.91 ms | 31.01 ms | 1,842.86 ms | 29.19 ms |
| Peak process RSS, 10,000,000 rows | 266.91 MiB | 496.23 MiB | 205.03 MiB | 335.81 MiB |

Consolidation takes a median 204.20 ms at ten million rows. RSS is the
process high-water mark including load, queries and consolidation. The
logical 10-million-row fixture represents 240 MB of BIGINT cells. Memory
representations and bytes read vary by engine. Unfiltered COUNT is retained
as a metadata-sensitive control. The shape here has eight dense groups,
one participant, and resident memory.

Warm medians use seven timings within each process and four process
rotations per shape. The [raw observations](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/analytical/raw.jsonl.gz) preserve
the first and warm latencies, exact digests, materialized values and
order. The [summary](https://github.com/gipidevdor/GlifiStore/blob/698fa2b7b91a3f9e35a7f9fcfbbc0c679ac41974/engineering/evidence/native-matched-reference-local-2026-12-06/analytical/summary.csv) also records setup in a
separate series because the columnar reference uses its ingestion appender.

### Reproduction

Use the [same Release build](README.md#reproduction), the
[pinned columnar library](analytical/reference-library.log) and the
[probe source](analytical/analytical-scale.cpp). Build the probe with
`sh analytical/build-analytical-scale.sh SOURCE RELEASE CPP COLUMNAR_C_SDK ROW_REFERENCE_PREFIX OUTPUT`.
Use `analytical/worker-config.cpp` with the same build command for worker
readback. Run `python3 analytical/run-analytical.py OUTPUT SCRATCH_RESULTS`
for a fresh serial series. The [observation log](analytical/observations.log)
records the accepted single-table confirmation. The probe records exact
input/output populations described by the
[operational model](../../../docs/spec/models/native-reference-scale.md#three-engine-analytical-control).
