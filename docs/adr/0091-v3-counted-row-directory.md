# ADR 0091: Counted V3 row-directory branches

## Status

Accepted bounded refinement of the existing V3 row directory. Activation and
performance claims are limited to the implemented and qualified paths in the
[order-statistic model](../spec/models/v3-order-statistic-row-directory.md).

## Decision

Encode the live cardinality of each ordered child prefix in mode 2 of the
existing directory branch body. The ordinary compact leaves retain their
format. Existing mode-0 branches continue to decode and remain mode 0 during
partial copy. Complete canonical directory construction emits counted branches.
The planner uses their exact capacity before reserving frames. Append, point
replacement, erasure and bounded path unions preserve the reached branch mode
and the exact live-count delta. Zero live rows in a subtree are representable.

Counts alone carry no authority to skip validation. The SQL owner may use a
rank only under an exact retained complete directory proof, obtained from the
checked catalog traversal or from a canonical construction and its checked
publication lineage. A missing proof declines the acceleration. Proofs bind
the actual file owner, retained epoch, descriptor's directory reference and
live count. A ranked lookup independently checks the reached edge's claimed
count against its child and identifies the same live RowId as the existing
point lookup. Ordinary row validation, checked work, WAL and acknowledgement
semantics remain in force.

This supports precise equality UPDATE work charging on fragmented RowIds and
precise encounter-prefix work for an admitted small bounded key interval. It
keeps one catalog, the same primary index and V3's existing authority. Older
mode-0 files and snapshots remain readable; a complete canonical rebuild
supplies counted branches. An implementation without mode 2 rejects a reached
counted branch.

## Consequences

Internal fanout changes from 679 to 509. The model describes exact page bounds,
state transitions, count authority and error ordering. The rank calculation
needs only the checked path and the selected leaf. The canonical source
construction and each rewritten ancestor calculate cardinality using their
bounded child array. General rank/select pagination, persistent composite and
secondary indexes, count-based reclamation and a compact run encoding remain
separate refinements.
