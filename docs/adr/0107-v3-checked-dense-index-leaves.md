# ADR 0107 — Reuse the checked dense row sequence for unary index leaves

## Decision

Admit a bounded typed BIGINT leaf builder only for an exact private unary
construction with checked unit-step keys and RowIds. Keep the synchronous
key-ordinal callback, including bounds, strict order and one-entry lookahead
at a leaf boundary. Derive the two checked coordinates from the first observed
record and ordinal. Use the existing typed index encoder and the ordinary
private fence stream. The transaction still prepares all checked after-images
before writer arming and the normal V3 authority owns every durable transition.

The [replacement model](../spec/models/v3-streamed-table-replacement.md#checked-dense-unary-leaf-transfer)
records the ownership relation, observable work, fallback, resource bounds and
byte-equivalence obligations. No borrowed row crosses a callback. The sole
private input remains immutable for the plan's lifetime.

## Consequences

The private builder can avoid a second payload traversal even when the row
source exceeds memory. Tables with gaps, mixed shapes, TEXT, tuples or missing
construction authority use ordinary key reconstruction. Consecutive coordinates
may start above the first RowId or at a negative signed key. The physical
layout of index leaves, fence grouping, staged quota, WAL and synchronization
order remain governed by their existing decisions. The endpoint witness is
private preparation state until successful publication to the exact file owner.

Local verification must include canonical file equality against ordinary
packing, competing lookahead errors, payload geometry, row and column
placements, signed extrema, fault schedules and paired acknowledged and
checkpoint-inclusive cost. Physical durability qualification remains open.
