# ADR 0076 — Retain row-backed physical ownership during consolidation

Accepted on 2026-12-22 for GFS-FINAL-PAGED-HTAP-001 and GFS-TX-001.

A durable table can request COLUMN or HYBRID placement while the
existing deterministic segment admission retains row-backed physical
records. A logical consolidation of such a table does not change any
row, key, schema, stable RowId, or physical placement. When the old
manifest is null and the current placement rule still selects row
records, use the exact checked catalog checkpoint to obtain the live
count. Retain the current file's registered epoch and the complete
predecessor descriptor as a private placement witness.

At commit, verify the witness's file authority, exact predecessor and
schema against the latest admitted catalog. This permits disjoint
rebasing and rejects a changed observed table. The new descriptor
sets its consolidated prefix to the checked live count and advances
its table revision. Retain the exact previous schema, directory,
index, row and overflow references, and their logical record versions.
No replacement row or key source is needed for this placement. The
ordinary segment preparation and mixed catalog publication retain
their established checks. All selected changes publish through the
existing single V3 commit.

The [operational model](../spec/models/v3-paged-consolidation.md#retained-row-backed-placement)
defines checkpoint admission, guarded publication, bounds, failure
ordering and verification obligations. No new wire mode or physical
page owner is introduced.
