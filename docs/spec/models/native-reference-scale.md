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

The optional `--capacity` run exercises the [default V2 capacity](default-v2-capacity.md).
It loads 1,000,000 rows and 30 columns in one native `.gsdb` opened with default
options. After loading, the next row must fail before value evaluation and the
private count must remain one million. The run commits, checks `COUNT(*)` and
the complete 30-column primary-key result, observes a private point update,
rolls it back, then closes and reopens the same database. Count and point
checks gate emission of the record. The capacity witness runs either directly
on the delta or after consolidation and uses the same bind batch shape and
phase accounting as the scale comparison.
