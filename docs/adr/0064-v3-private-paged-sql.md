# ADR 0064 — Build durable SQL mutations in private pages

Accepted for GFS-SQL-001, GFS-TX-001 and GFS-FINAL-PAGED-HTAP-001.

A durable transaction binds to one retained V3 root and keeps each changed
table in a private checked row owner. A statement prepares a new owner
before it can replace the transaction's prior owner. Reads resolve changed
names against that owner and unchanged names against the retained root.

At commit the database compares observed names and revisions against the
latest root. Compatible changes are encoded using that root's allocation
authority and installed together by the V3 WAL. The row owners use live
identities and can be read independently of final addresses, so unrelated
commits can be retained without changing a statement's private view.

The [operational model](../spec/models/v3-private-paged-sql.md) defines
the resource bounds, logical admission and publication transitions.
