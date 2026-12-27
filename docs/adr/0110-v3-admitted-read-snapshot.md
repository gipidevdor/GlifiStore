# ADR 0110 — Acquire a durable autocommit snapshot after lane admission

## Decision [I]

Amend [ADR 0055](0055-durable-paged-sql-snapshots.md) for standalone
durable SELECTs. Waiting on a cache lane while holding the selected generation
can delay reclamation even before a query reads its first page. Increasing
the number of lanes would increase retained cache space and leave the same
dependency under saturation.

Select the current published root inside the admitted shared file gate.
Keep the root for the whole evaluation. Admission consumes O(1) queue
storage per waiter up to the configured cap and no queued autocommit
snapshot references. Explicit transactions retain their own prior view
through admission. A publication during the wait can now become visible
to the standalone statement. A full queue still rejects the operation
under the [admission model](../spec/models/v3-concurrent-select.md).
Health checks and acquisition failures precede any page access.

## Scope and evidence

This changes the read visibility point inside an overlapping call. File
format, redo protocol and explicit transaction isolation are unchanged.
Reverting the admission order requires no migration. The gate can still
delay writers during long reads. No fairness or deadline follows from
the queue bound. Exercise a publication before lane release with both
fresh and previously pinned reads in the
[concurrency fixture](../../tests/concurrent_writer_fault_tests.cpp).
See GFS-TX-001 and GFS-HAZ-002 in the [project record](../../engineering/project.json).
