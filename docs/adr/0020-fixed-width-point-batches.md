# ADR 0020 — Batch fixed-width point edits through v2

- Status accepted
- Requirements GFS-TX-001, GFS-TX-TABLE-001, GFS-PAGE-WAL-001
- Prior model [fixed-width point batches](../spec/models/fixed-width-point-batches.md)
- Composition [single point commit](0016-fixed-width-v2-point-update.md) and [same-extent pages](0019-same-extent-page-commit.md)

A file transaction can retain up to 16 distinct fixed-width BIGINT
edits while every successful mutation preserves original coordinates.
Repeated updates retain the committed expected bytes and change their final
replacement. Several edits prepare only the touched existing pages and
reuse one WAL commit. A single edit retains its original fixed-patch path.
Complete encoding handles other statements and stale coordinates after a
disjoint merge. The catalog and v2 file formats stay the same.
