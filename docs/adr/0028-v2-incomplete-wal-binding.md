# ADR 0028 — Bind incomplete v2 WAL headers to the selected base

- Status accepted for the v2 snapshot owner
- Authorities [v2 container](../spec/storage-v2.md), [incremental WAL model](../spec/models/incremental-page-wal.md)
- Refines [ADR 0008](0008-incremental-page-wal.md) and [ADR 0027](0027-exclusive-wal-handles.md)

An interrupted v2 commit writes its header before it applies anything to
the main file. A valid header with an incomplete body therefore has to bind
to the selected base descriptor. A file identity alone does not distinguish
the pending prefix from a different generation or checkpoint of the same file.

With a complete, valid header and an incomplete body, require the selected
root to match the header's base generation, length and payload checksum in
addition to its identity. An inconsistent pair returns `corruption` and
preserves both files. A matching pair validates the checkpoint before
retiring the incomplete log. A prefix shorter than the header follows the
existing uncommitted classification and checkpoint validation. Complete log
recovery keeps the base-or-target rule and existing sync ordering.

The format and successful write path remain compatible. The admission check
distinguishes native interrupted writes from inconsistent file pairs. Physical
power-loss qualification remains open.
