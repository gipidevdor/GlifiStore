# ADR 0023 — Extend record pages and use sparse v2 commits

- Status accepted for the bounded single-table paged catalog
- Requirement GFS-PAGED-SPARSE-COMMIT-001
- Prior model [multiple record pages and sparse commits](../spec/models/multipage-paged-commits.md)
- Composition [ADR 0022](0022-durable-paged-catalog.md) and [ADR 0019](0019-same-extent-page-commit.md)

The opt-in catalog grows from one record page to a bounded sequence of full
record pages. The existing small layout remains readable and writable. The
new payload version carries the record-page count, and its single leaf root
may move as the table grows. Rows retain insertion order and canonical typed
encoding. There is one durable row copy and one v2 WAL.

A validated same-length edit with the same primary keys and row order can
prepare only the metadata and touched record pages. The serialized owner
submits their full images to the existing same-extent writer. Other edits
use complete preparation. Both paths share the existing publication,
rejection, poison and recovery contract.
