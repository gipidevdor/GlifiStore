# ADR 0079 — Contiguous TEXT overflow descriptors

Accepted for native qualification on 2026-12-22 for GFS-STORAGE-001,
GFS-TX-001 and GFS-FINAL-PAGED-HTAP-001.

A large TEXT cell in an otherwise inline typed row can own a contiguous
run of ordinary overflow chunk pages. The explicit new cell tag identifies
its checked logical length and first qualified chunk. When fresh chunk
destinations form one consecutive same-birth sequence before the row page,
the row can retain those exact chunk coordinates without a separate
overflow-index page. Every chunk retains its original envelope, complete
table, row and column owner, logical extent, ordinal and payload checks.

The writer retains ordinary indexed overflow for externally indexed TEXT
keys, an externally carried row stream and fragmented destinations. Old
V3 cells, overflow indexes and chunks retain their wire representation and
reader semantics. The new cell tag uses the same descriptor width and the
ordinary row budget. All new references enter the existing graph walk,
commit, WAL and recovery authority. Older readers reject the new tag when
reached.

The [operational model](../spec/models/v3-contiguous-overflow.md) defines
admission, exact wire bytes, checked coordinates, ownership, failure and
resource bounds, and the native verification obligations.
