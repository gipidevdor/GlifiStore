# ADR 0033 — Prepare memory point updates by primary key

- Status accepted
- Requirements GFS-TX-001, GFS-STORAGE-001

Memory catalogs retain a checked primary-key lookup for eligible row
owners. Physical key order supplies an allocation-free witness when
possible. Other admitted orders use an immutable ordinal permutation
that borrows values from the existing rows.

An ordered BIGINT owner can prove consecutive keys by its checked endpoints
and row count. That proof admits direct ordinal resolution without an index
allocation.

A matching point UPDATE binds and evaluates against the original row.
It stages only the checked non-key replacements and their exact change
to the catalog byte extent. Point-only transactions retain that proof
when merging disjoint writes under the existing table-revision checks.
General mutations still derive the exact extent through complete checked
validation. Lookup metadata and memory extent proofs are private to the
engine. They have no persistent encoding and use the existing snapshot
publication authority.

The shared delta directory from [ADR 0018](0018-shared-delta-row-blocks.md)
groups its block references. An indexed edit detaches only the selected
ownership path and its cell block. This reduces sharing work at larger
cardinalities and retains dense row ordinals and immutable snapshots.

- [Primary-key lookup](../spec/models/memory-primary-key-lookup.md)
- [SQL point preparation](../spec/models/memory-point-update.md)
- [Memory point transactions](../spec/models/memory-point-update-transactions.md)
