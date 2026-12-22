# ADR 0083 — Validate admitted exact-hit updates by row version

Accepted for native qualification on 2026-12-22 for GFS-TX-001,
GFS-TX-TABLE-001 and GFS-FINAL-PAGED-HTAP-001.

The ordinary validation authority is the table revision. For one strictly
admitted, bounded sparse UPDATE-only table dependency, use the existing
checked stable RowId and record version under both retained roots. Verify
the complete row values, immutable primary-index identity, schema and
placement guards and an actually changed row-directory root before
rebinding the private replacement overlay to the
latest exact owner. The serialized writer and durability protocol remain
the publication authority.

This permits disjoint point updates prepared against a shared snapshot to
publish consecutively. A changed selected record, missed or failed
observation, query, range or unsupported shape preserves the existing
coarse conflict rule. The checked table revision is still required for
general statements. There is no new file format or per-row commit lock.

The [operational model](../spec/models/v3-row-version-validation.md)
defines admission, transition outcomes, lifetime and bounds.
