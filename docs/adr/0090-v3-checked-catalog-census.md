# ADR 0090 — Reuse checked primary-index paths during native catalog census

## Status

Accepted refinement of the native file-backed logical accounting and
private checkpoint admission paths. The implementation and its qualification
scope are governed by the [operational model](../spec/models/v3-catalog-census-reuse.md).

## Decision

Keep the full checked catalog and reached row-payload validation on an
untrusted reopened file. Within the existing exact file/epoch and serialized
access contract, reuse a bounded private checked primary-index frame at
each active lookup depth for inline BIGINT keys. Each row still obtains
its exact checked key and RowId through the ordinary index comparator and
edge traversal. The first-to-last consecutive path proof covers every
reachable node and leaf slot, permitting the second index census to be
omitted only after that complete proof; all other shapes keep the original
full index walk. The logical page-read budget retains both the per-row
lookups and the full index traversal's exact charges. Native physical I/O
and its reached failures remain observable on every required transfer.

For eligible nonnullable BIGINT records without a compound key, validate
the entire inline carrier and use the exact canonical fixed row width. The
ordinary decoder handles unsuccessful projection admission and other
schemas. Dense column rows use their existing bounded checked source.
Retain no cached node or coverage observation outside the completed census;
the existing independently measured extent/cache ownership governs
successful publication preparation.

## Consequences

The ordinary scanner stays authoritative for row and index verification,
nonmonotone or incomplete index coverage, malformed data, callback-owned
readers and recovery. The optimization removes repeated immutable page
transfer and decode and can avoid the second index traversal. It adds no
persistent wire representation, alternate catalog, transaction authority,
commit synchronization or recovery protocol. General persisted extent
proofs and skipping validation of untrusted reached payloads remain open.
The implementation and tests must preserve read-budget accounting and first
reached failures across accepted and declined paths.
