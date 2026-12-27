# ADR 0077 — Compact row-page slots with relative RowIds

Accepted on 2026-12-22 for GFS-STORAGE-001 and GFS-V3-ROW-OPS-001.

The V3 row role admits mode one when all records have the page's birth
as their logical version and their strictly increasing RowIds fit a
checked 16-bit span from the first RowId. Its header retains that first
identity and each slot stores a relative RowId, offset and length in six
bytes. The ordinary role retains its 24-byte header, 20-byte slots and
full per-record identities and versions. The packed table writer uses
mode one for admitted pages, with an ordinary page fallback for sparse
identities. The existing maximum slot count and record size are retained.

The locator still carries the qualified page reference and one-based
slot. The decoder compares the reconstructed identity and version with
the exact directory witness. All row value modes, ownership and WAL
frame bytes retain their contracts. Current software reads both row
roles, while earlier software rejects the new mode when reached. The
[operational model](../spec/models/v3-compact-row-page-slots.md) defines
admission, bounds and native verification.
