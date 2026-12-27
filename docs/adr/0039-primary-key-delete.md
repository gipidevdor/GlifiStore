# ADR 0039: stage keyed DELETE through shared row blocks

Date: 2026-12-05. Status: accepted for this bounded prototype increment.

A checked primary-key equality identifies at most one visible row. Preserve
survivor order by storing a bounded logical deletion map over fixed-size row
blocks. Stage the changed block and successor key witness before publication.
Readers retain their original block owners and ordinal mapping. A dense
catalog encoder traverses the visible rows in their original order.

An ordinary file transaction consisting only of checked DELETE misses can
publish its usual generation and table revisions without encoding the
catalog again. When the transaction still uses its original snapshot, submit
the existing checked generation patch through the fixed-width WAL path. A
successful row change, format transition or stale snapshot takes the usual
commit route. File bytes, synchronization order and recovery authority follow
the existing contracts.

The [operational model](../spec/models/primary-key-delete.md) defines the
admission bounds, exact SQL work accounting and required validation.
