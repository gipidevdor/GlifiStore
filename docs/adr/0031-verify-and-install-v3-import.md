# ADR 0031 — Build and verify a private v3 import before installation

- Status accepted refinement of [ADR 0024](0024-final-paged-htap.md) and [ADR 0030](0030-v3-typed-pages-and-offline-publication.md)
- Requirement GFS-FINAL-PAGED-HTAP-001

An offline converter holds the exclusive admitted source. It builds a
fresh V3 main in a privately owned child directory of the destination
parent. Pages are written in fresh physical order and the matching anchors
are written and synchronized after the full graph. The private stage has no
live readers or prior acknowledged state. Its page emission requires no
incremental WAL commit. Stage failure discards private work.

Reopen the sealed stage through the ordinary V3 file decoder, verify the
typed logical graph against the source, then install it in one no-replace
namespace operation and synchronize the destination parent. Preserve the
source through either outcome. The converter returns a verified anchor
after a successful install or an indeterminate error when the installed
name cannot be confirmed durable. Stage cleanup is confined to its separate
directory.

The converter maps admitted rows to V3 row pages and retains the requested
layout separately from placement. Long names borrow their full bytes from the
checked schema stream. The primary index reads long TEXT keys from the row's
checked overflow chunks. The durable catalog identity checkpoint retains the
TableId high-water with the replacement name root. Live catalog admission and
transactional page reuse still follow the
[final integration gates](../roadmap.md#final-integration-gates).
[Operational model](../spec/models/v3-offline-import.md)
