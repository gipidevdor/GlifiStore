# ADR 0021 — Compose typed rows and indexes under snapshot v2

- Status accepted for the internal same-extent component
- Requirements GFS-PAGED-BIGINT-ROWS-001, GFS-RECORD-PAGES-001, GFS-INDEX-PAGES-001
- Prior models [typed inline row records](../spec/models/typed-row-record.md) and [paged BIGINT rows](../spec/models/paged-bigint-rows.md)
- Composition [same-extent pages](0019-same-extent-page-commit.md) and [index insertion](../spec/models/index-insert-planning.md)

The storage milestone needs a typed record path and an index plan sourced
from the same snapshot generation as its records. Individual page codecs and
the same-extent v2 commit already provide the required image boundaries.

Reuse the existing catalog cell encoding for inline row records. An internal
BIGINT primary-key point index uses an eight-byte little-endian key token. The
leaf's existing unsigned record identifier carries a one-based record page
and a positive local slot. Reaching a slot confirms both its typed schema and
its primary key. The index compares key bytes, so this contract covers point
equality. A signed range key and traversal need their own order contract.

The caller supplies a tree root, height, expected generation, record page and
exclusive page reservations. A plan copies only the affected record page and
the index replacement path. It privately owns one sorted sequence of full
images and the candidate next root. Installation submits those images to the
existing v2 WAL on the same serialized owner and targets the planned next
generation. A returned root may be used after installation succeeds. An
indeterminate installation needs reopen and reconciliation under ADR 0019.

This increment gives v2 a typed record/index composition while keeping the
existing SQL catalog and transaction path as their authority. Durable catalog
root placement, reservation and page retirement, overflow records and SQL
routing remain distinct dependencies. Those steps need their own visibility,
recovery and compatibility review before production adoption.
