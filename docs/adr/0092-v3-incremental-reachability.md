# ADR 0092 — Reuse checked immutable table reachability

Accepted as a bounded native-owner refinement for GFS-STORAGE-001,
GFS-TX-001 and GFS-FINAL-PAGED-HTAP-001. Native qualification of the
admitted profile governs its default admission.

Keep the explicit reclamation operation, one catalog, current participant
horizon and checked Reserve publication. Carry forward bounded exact
subgraph witnesses of unchanged tables within the exclusive file owner.
Each maintenance call checks actual catalog and table descriptors. A
qualified reusable witness contributes its complete physical live set and
original logical read count to the new census. A replaced old address
invalidates every witness whose set intersects it before target adoption.
Unknown paths, oversized tables, new owners, raw commits and recovery retain
the ordinary typed walk. No new durable format or allocation authority is
introduced.

The [operational model](../spec/models/v3-incremental-reachability.md)
defines precise bounds, failure order and verification obligations. This
refinement removes repeated typed graph reads across disjoint publications;
the persisted retirement ledger remains a separate future contract.
