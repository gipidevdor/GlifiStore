# ADR 0096 — Extend prepared consolidation to fixed-coordinate groups

## Status

Implemented and locally verified in the explicitly enabled prepared profile.
The [native campaign](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/mixed-results.md)
contains 24 accepted observations over four shapes and three pairs per shape.

## Decision

Reuse the V3 signed coordinate column group, stable schema type tag,
canonical validity bitmap, segment owner and checked radix directory of
ADR 0085. Apply the full staged and bounded incremental placement authority
of ADR 0088 to admitted nullable BIGINT and mixed exact-coordinate schemas.
The existing dense nonnullable BIGINT source retains its exact native scratch
representation and worker callback. The other admitted source stages an
explicit little-endian signed coordinate stream and one canonical per-row
validity word before calling the same group writer. A clean retained group
checks its original locator, complete reached typed tile and exact canonical
row width without constructing an owning row.

Retain the checked catalog and dense RowId admission, the eight dirty-group
cap, exact original versions and qualified unchanged paths for incremental
placement. A schema, geometry, rank or resource decline follows its existing
full or ordinary staging route. Mixed mutation admission and background
placement are independent contracts. No new durable wire mode or second
publication authority is needed. The
[operative model](../spec/models/v3-incremental-column-groups.md#fixed-coordinate-and-nullable-extension)
specifies the private scratch bounds, typed validation, fallback and native
verification obligations.

## Evidence and residual obligations

The measured workload adds 32 rows to a mixed eight-column segment,
including nullable BOOLEAN and DECIMAL, exact temporal and interval
coordinates and an entirely NULL BIGINT column. At one million rows the
second public consolidation retains all 558 clean groups and all row
versions. Median latency moves from 1,350.034 to 247.518 ms, main-file
growth from 4,838 to 11 pages and process-attributed writes from 302.516
to 0.238 MiB. Peak RSS moves from 14.672 to 17.031 MiB. The 7,199-row
geometry-crossing control rebuilds the segment with 43 new pages in
both revisions, and the complete row and locator oracles pass.

Native tests exercise the nullable BIGINT existing mode, mixed mode,
packed-geometry fallback, pinned epochs, malformed reached typed tiles,
intervening writers, private transfer rejection and after-arm recovery.
Mixed structural DML can still reconstruct the prefix, so the measured
boundary begins after the append. Further mutation specialization, typed
parallel encoding, variable-width and approximate column storage,
multi-segment placement and background scheduling retain their own
qualification obligations. Platform power-loss durability remains open.
