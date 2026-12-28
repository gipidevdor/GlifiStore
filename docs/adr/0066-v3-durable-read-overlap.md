# ADR 0066 — Overlap checked V3 reads with admitted durable transfers

Accepted on 2026-12-21 for GFS-FINAL-PAGED-HTAP-001 and GFS-TX-001.

The database separates its single writer serialization from shared file
metadata access. A prepared writer retains its exclusive writer ownership
while releasing the file gate around the existing WAL and home-file
transport only when checked allocation establishes that every written
content address is outside all readable retained roots. The initial
admission permits a fresh tail and the sole qualified predecessor RootSet
reuse. Other reused destinations and reclamation keep the ordinary
exclusive gate.

Under uninterrupted writer ownership also admit checked direct autocommit
UPDATE and DELETE discovery and construction using positional reads and
private output only. Extend the admitted keyless VALUES evaluation window
through its image plan. A private layout is not a reservation. The same
exclusive gate protects mutable cache admission and physical publication
under the [statement rules](../spec/models/v3-durable-read-overlap.md#direct-statement-planning-i).
The writer mutex is still occupied for the complete plan. This permits
more reader overlap and can defer acquisition of the publication gate.

Readers retain their checked immutable roots, bounded private SELECT lanes
and ordinary page admissions. The writer exposes no target epoch or mutable
file metadata during transfer. It reacquires the exclusive gate before
adopting the acknowledged root, publishing SQL construction witnesses or
accounting, and before returning an indeterminate failure. The writer-local
armed phase is separate from terminal poisoned-file health.

This decision preserves the existing V3 encoding, synchronized WAL and
home-write order, dual-anchor synchronization, retirement, recovery and
SQL publication point. It changes admission of overlapping operations,
with the states, nonintersection proof, failure boundaries and evidence
obligations in the [operational model](../spec/models/v3-durable-read-overlap.md).
The [root ownership](0053-v3-file-root-ownership.md),
[SQL snapshot](0055-durable-paged-sql-snapshots.md),
[RootSet retirement](0057-v3-root-set-retirement.md) and
[reclamation](0058-v3-page-reclamation.md) decisions continue to govern their
respective authorities.
