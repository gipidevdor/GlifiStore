# ADR 0094 — Independent V3 exact-hit publication

Status: Implemented and locally measured for the admitted exact-hit profile.

The existing immutable root and record identities permit successful exact-hit
fixed-width primary UPDATEs to commute when their selected stable rows are
independent. Requiring an unchanged primary-index root and live membership
rejects independent inserts and deletes, and restricting group publication to
one table discards disjoint work already admitted to the bounded rendezvous.

Retain each admitted statement's successful work bound in its private overlay.
Validate the current row count against the intersection of those bounds and
check every selected original/current key, RowId, version and complete value
under the actual retained owners. Retain the conservative schema, placement
and metadata-only revision guards. Invalidate encounter-rank evidence when its
source directory changes. Exact-hit multi-table transactions validate each
written table and retain the current checked catalog resource extent.

Extend the bounded group to disjoint table/key pairs. Use a single private
catalog writer to stage per-table sparse row-directory replacements and their
descriptors, then publish the catalog root through the existing file authority.
The ordinary plan remains available for an unsupported or definitely rejected
sparse shape. All previous durability, reached-error, rollback and indeterminate
outcomes apply to the complete publication. No wire field or durability
contract is added. No statement acquires a second authority.

See the [row-version model](../spec/models/v3-row-version-validation.md),
[logical revisions](../spec/models/v3-logical-table-revisions.md) and
[bounded group publication](../spec/models/v3-bounded-group-commit.md) for
guards, proof obligations, limits and failure outcomes. General SQL, predicate
and absence validation remain separate refinement obligations.

The local native campaign covers two three-BIGINT tables at 10,000 and
100,000 rows each, 32 independent exact primary UPDATEs, one and eight
participants, unchanged membership and independent insert/delete membership
changes. Five paired repetitions per profile and mode retain complete cell
and reopen oracles. At 100,000 rows per table and eight writers, the grouped
COW profile improved the complete durable update throughput by median paired
ratios of 4.24 with unchanged membership and 2.60 with stale membership,
relative to the preceding implementation in the same mode. Every stale
candidate observation had zero update conflicts, compared with 32 on the
preceding mode. The same-mode singleton stale throughput stayed approximately
unchanged despite eliminating its retries. The optional deferred home
checkpoint has its separate admission and evidence under
[ADR 0093](0093-v3-deferred-home-checkpoint.md).

See the [local multi-table results](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/multi-table-results.md)
and [paired ratios](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/multi-table-ratios.csv).
The observations qualify the measured shapes on the recorded native host.
General predicate serializability, arbitrary grouped transactions and physical
device durability qualification remain open.
