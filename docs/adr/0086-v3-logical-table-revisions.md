# ADR 0086 — Separate logical table and physical placement revisions

Accepted for native qualification for GFS-TX-001, GFS-TX-TABLE-001 and
GFS-STORAGE-001.

The physical table revision remains the checked row-version and binding
boundary. A distinct optional logical revision records the last SQL
mutation. Pure consolidation uses its existing checked private owner to
retain the logical revision while advancing placement. Ordinary creation
and all logical mutations advance both revisions, including an admitted
all-miss mutation.

A version 3 table descriptor adds one checked eight-byte logical revision
to its consolidated body only when the two revisions differ. Versions 1
and 2 retain implicit equality. The added field never supplies page or
allocation authority.

Writing transactions validate observed-only tables by logical revision
and can rebind admitted unchanged-key exact-hit updates across pure
placement changes with exact row-identity/value checks. Other same-table
writes continue to use their existing physical revision rule. The
[operational model](../spec/models/v3-logical-table-revisions.md) defines the
owner, wire, validation, publication and qualification obligations.
