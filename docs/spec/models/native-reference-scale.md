# Native reference scale measurement

The opt-in development probe compares three owners on admitted integer fixtures.
Its storage modes are memory and durable file. Its layouts are a single
relation or an ordered sequence of independent relations, each in its own
database. Partitioned reads are dispatched and combined by the client.

| State and guard | Transition and observation |
| --- | --- |
| Arguments. Choose a known engine, medium, layout, 1 to 1,000,000 rows and 3 to 30 columns. | Prepare one deterministic fixture and bounded insert batch shape. Reject invalid arguments before opening an owner. |
| Load. Open a fresh owner and create its schema. Insert in one transaction per relation. | Commit the complete relation. On the first proven capacity rejection, roll back and check the committed table is empty. Other failures abort the observation. |
| Ready. Each loaded relation has committed. | For the reference durable owner, explicitly checkpoint. In the consolidated profile, consolidate each GlifiStore owner and measure the operation. |
| Read. Borrow the ready owners. | Execute public SQL and materialize integer results in order. Compare every result with a fixture oracle. Record the first and repeated latency and the exact result digest. |
| Roll back. Stage a point write against the selected owner. | Roll back, then check that the original point remains visible. |
| Reopen. Durable owners have completed their reads. | Release all owners, open the same names again and check the total row count. The operating system controls file cache residency. |
| Record. All required outcome and oracle checks passed. | Report the elapsed phases, current and peak process RSS, files' byte counts and reference-library settings. Each invocation has a fresh process. |

The probe uses at most 32 rows per bind and 33,000 rows per partition.
For (N) rows, (C) columns, (P) owners and (K) output cells, fixture
generation is (O(NC)) with (O(C)) batch space since the batch size is
constant. The probe retains (O(P)) owner handles and (O(K)) temporary
result cells. It measures each engine's own preparation, storage, execution
and I/O costs. Shard-local queries use the same schema and scopes on both
engines. An owner that reaches a resource guard cannot contribute successful
query timings.

Peak RSS is a high-water mark spanning the process. Current RSS is sampled
after each phase on a live owner. The driver serializes trials, bounds runtime,
keeps output from verified trials and removes isolated scratch data.

The optional `--capacity` run has a
[native V3 witness](../../../engineering/evidence/native-v3-sql-capacity-local-2026-12-11/README.md).
It loads 1,000,000 rows and 30 columns in one native `.gsdb` opened with default
options. After loading, the next row must fail before value evaluation and the
private count must remain one million. The run commits, checks `COUNT(*)` and
the complete 30-column primary-key result, observes a private point update,
rolls it back, then closes and reopens the same database. Count and point
checks gate emission of the record. The capacity witness runs either directly
on the delta or after consolidation and uses the same bind batch shape and
phase accounting as the scale comparison.

## Durable V3 comparison

The [current V3 campaign](../../../engineering/evidence/native-v3-paged-reference-2026-12-13/README.md)
retains three fresh-process observations per profile, the two capacity witnesses,
and isolated committed update and ordering controls. The
[previous V3 campaign](../../../engineering/evidence/native-v3-storage-gaps-local-2026-12-12/README.md)
uses one table and includes fresh loads with and without explicit consolidation.
The full probe verifies the derived self-join at 1,000,000 rows in both layouts.
In the matched million-row comparison it uses the same five queries as the
[earlier V3 source](../../../engineering/evidence/native-v3-reference-local-2026-12-12/README.md),
whose self-join hit the work cap. Each result is checked against an independent oracle.

The ready interval separately accounts for open and DDL, load, commit,
checkpoint and consolidation. The checkpoint follows the reference
commit, while V3 retires its WAL inside its commit. Reopen measures
close and open before the subsequent verification queries.

## Three-engine analytical control

The control compares the GlifiStore delta and consolidated layouts with the
row-oriented and column-oriented reference engines. Each process owns one
in-memory database, with one query participant and unindexed relations of three
non-null BIGINT columns. A shape admits at most 1,000,000 rows per relation
and 30,000,000 cells in its catalog. The global IDs are consecutive, the value
is `id % 997 - 498` and the group is `id % 8`.

| State and guard | Transition and observation |
| --- | --- |
| Input, admitted dimensions | Construct equally sized relations with identical rows. Check the requested worker setting. Record ingestion before any timed reads. |
| Loaded | In the consolidated GlifiStore population, complete consolidation and report its time separately. Prepare independent per-relation and total integer oracles. |
| Ready, query shape | Execute one SQL query per relation for COUNT, filtered COUNT, filtered SUM or grouped COUNT. Fetch owned result cells, fold each result into the client aggregate and keep result order explicit. Report the first and successive query intervals. |
| Verified | Check every relation's result and the final folded result. Record the digest and isolated process peak RSS. A rejected or mismatched run discards its timing. |

The 10,000,000-row population uses ten relations of 1,000,000 rows in one
catalog. Its elapsed time includes client dispatch and combination across
the relations. If a local execution budget requires narrower relations, use
the same smaller relation size in every backend and identify that population
separately. A one-relation query stays within the product's row bound.

For `N` logical rows and `P` relations, setup reads and owns `O(N)` input
cells. Each analytical invocation performs `P` SQL calls and `O(P)` client
work with a constant eight-group accumulator. Each engine accounts for its
internal scan, aggregation and materialization work. The probe stages no
selected input rows in the client. A retained peak includes load and
consolidation. The runner serializes independent processes, balances process
order and compares both rows and digests before accepting a population.
