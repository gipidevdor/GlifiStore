# ADR 0109 — Verify and publish a fresh V3 file pair

## Decision [I]

Keep V3 ownership, logical identity and recovery. An explicit synchronous
backup excludes other publications and checks the current logical and
physical catalog before settling checkpoint debt. Publish a checked copy
only at a fresh name after synchronizing its own empty WAL. A checkpoint
can block other work and fully copying the extent can consume more blocks
than a sparse source. This cost buys one independently openable generation
without a second catalog authority. Copying active paths independently
would permit crossing publication boundaries. A history of SQL statements
cannot preserve incarnation and recovery state.

A failed source checkpoint uses the existing recovery authority. Failure
after installing the destination may require inspecting that pair. The source
and destination are independent copies with the same identity and their
sidecars must stay separate. Preserve the prior release and original files
for reversal. Changes to V3 encoding or a migration reader require separate
admission. The [backup transitions](../spec/models/v3-verified-backup.md),
[current content audit](../spec/models/v3-current-content-verification.md)
and [client contract](../spec/client-semantics-v1.md) define the scope.

## Reader admission refinement

Retain the writer mutex across the entire operation. Both integrity and
backup admit the installed boundary with the exclusive reader gate. Allow
readers during the immutable graph walk and private SQL reconstruction.
The writer alone freezes health, file roots and home pages. Borrow no
lane scratch or mutable binding during this interval. Reacquire the gate
with ordinary writer demand and recheck health and the exact owner before
installing any derived fact. Failed walks can discard private work directly.
Keep the gate for backup name checks, source settlement and pair verification.
Release it again before copying the verified source. Independent
positional reads are compatible with copying and comparing a stable extent.
Retaining only the SQL generation would permit changes to historical bytes
and anchor slots. Keep every source mutation and health decision inside the
exclusive phases. This changes reader scheduling without changing any barrier,
destination authority, recovery choice or persistent byte.

Exercise normal and damaged sources, replacement guards, checked target
transfers, failure under VFS injection and reopen with the public owner.
The protocol keeps format and commit barriers under the existing V3
requirements. It leaves physical interruption and media qualification open.
