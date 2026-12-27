# ADR 0106 — Reuse complete checked dense row-page reachability

## Decision

Retain bounded row-page witnesses under the current exclusive V3 maintenance
owner. A witness consists only of checked immutable page/schema coordinates and
the complete dense slot relation already reached and verified by the ordinary
census. The exact actual directory still establishes current reachability.

Reuse the existing empty BIGINT projection to establish a complete inline
value proof for the nonnullable fixed-width schema. Declined shapes use the
ordinary typed decoder. A complete row-page proof can account for an identical
logical read and occupied address during a later changed-table census. Capture
of the containing table includes replayed reads. The existing allocation
exclusions, ordered locator checks and physical reuse invalidation remain
mandatory.

The [operational model](../spec/models/v3-dense-row-reachability.md) defines
admission, bounds and verification. The physical publication, persistent
format, participant horizon, raw admission and complete-WAL recovery retain
their existing authority.

## Consequences

Repeated maintenance after a row directory path copy may reuse complete
unchanged inline row-page witnesses while checking changed subgraphs on the
actual owner. Cold maintenance may avoid constructing unobserved values where
an exact typed inline carrier proves every cell valid. The whole-table cache
and the bounded row-page cache retain separate owner evidence. All other
schemas and partial captures preserve their ordinary traversal. Native
qualification must demonstrate the measured costs and verify identical
reclaimed addresses and exact durable successor contents.

## Local native qualification

The [paired reclamation report](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-results.md)
contains 24 accepted observations through 999,999 rows by thirty columns. At that
extent, the measured cold and changed-table latency ratios are 0.255 and 0.119
with exact reclaimed addresses, identical final bytes and a preserved pinned
snapshot rejection. Cold and changed-table peak RSS each increase about 1.4 MiB.
The 128-row control retains a cold paired ratio of 1.310; the additional
[eight diagnostic observations](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-small-results.md)
yield 1.124 median ratio across four alternating pairs, identical write volume
and lower user CPU. The measured small cold latency penalty remains recorded.
The independent reached graph and recovery tests preserve the original
logical debit and admission contract. The bounded resident optimization requires the actual directory walk.
Persistent page retirement accounting remains open.
