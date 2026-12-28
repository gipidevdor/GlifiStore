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
edge traversal or the exact successor proof below. The first-to-last consecutive path proof covers every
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

The checked same-leaf successor refinement applies to both inline unary and
two-BIGINT indexes. Given the exact preceding hit and fully retained path,
an equal next slot has the same checked branch route. Debit the complete
path and compare its checked RowId without repeating ancestor comparisons.
An unavailable successor retains the ordinary lookup. Native row-backed
pair measurement validates the entire inline carrier and uses its two
declared key coordinates for exact lookup and strict ordering. Direct
native row-page opening shares the existing file authority and retains all
owner, extent and record checks. The model defines these guards and
refinement witnesses without changing the persistent or transaction
contract.

## Independent accounting across physical reclamation

Before reclamation, a writer lacking current owned accounting may copy
the exact independent checkpoint extent under the same owner, ordered-key
and page-budget admission as an unrelated append. A nonzero acknowledged
physical successor preserves the checked catalog reference. Only then may
the writer install the prepared accounting with the successor anchor.
Allocation failure skips this optional copy. The SQL checkpoint keeps its
original owner. This decision adds a bounded table-vector copy to the cold
maintenance path and avoids repeating the catalog census on the next
admitted write. Qualification of this case is pending.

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

The updated native [pair qualification](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-retained-checkpoint-results.md)
verifies all 72 reopened and retained-checkpoint observations through one
million rows. Full checkpoint establishment falls from 474.389 to
70.922 ms with paired median ratio 0.14950; the first mutation in the
[reopened profile](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-results.md)
observes 475.179 to 72.782 ms. Main extent and attributed bytes written
are unchanged. The retained durable DELETE control has paired latency
ratio 1.153. Full cold completeness and an unproved negative query
still require their respective authoritative scans.
