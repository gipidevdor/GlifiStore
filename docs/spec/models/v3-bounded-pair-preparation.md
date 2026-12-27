# V3 bounded pair mutation preparation [I]

- Requirements GFS-V3-ROW-OPS-001, GFS-FINAL-PAGED-HTAP-001, GFS-OPT-001, GFS-TX-001.
- Authority [ADR 0104](../../adr/0104-v3-bounded-pair-preparation.md), [pair publication](v3-pair-publication-witness.md), [private SQL](v3-private-paged-sql.md), [sparse edits](v3-sparse-transaction-write-set.md) and [composition](system-algebra.md).

For a checked row-backed two-BIGINT primary index, the logical operator
remains the complete ordinary mutation in encounter order. Its identity is
the declared signed key pair and stable RowId. The admitted predicate is the
exact tuple equality or conjunction of the two member equalities, including
reflected operands and SQL UNKNOWN for NULL. The same row can satisfy both
equalities at most once. Binding and comparison use the ordinary typed rules.

## States and guards

| State and guard | Transition and outcome |
| --- | --- |
| Untouched private table with an exact registered predecessor owner, zero physical and logical consolidated prefix, at most 32 nonnullable BIGINT columns, complete unique pair index and checked live count/footprint | Admit the exact fixed-work pair predicate and an UPDATE whose fixed-width assignment work together with all predicate visits fits the ordinary statement budget. Bind the ordinary statement. For DELETE the fixed predicate work already fits. Unsupported inputs select ordinary mutation before lookup. |
| Complete predecessor proof | Require a successful independent full checkpoint verification or the exact acknowledged pair construction with the actual epoch, descriptor and cardinality. A supplied extent or index root alone is insufficient. Verify the table's canonical byte and cell footprint. |
| Admitted predicate | Probe the exact pair through checked native index and record paths in the retained owner, within the point read limit. Either NULL coordinate has no match. A failed speculative read declines and resumes the ordinary encounter traversal. Every reached successful hit must own the complete row and its stable RowId. |
| Exact hit UPDATE | Charge the complete predicate work and evaluate every assignment once in ordinary assignment order against the original row. The fixed work proof ensures that moving predicate charges cannot cause a different budget failure. Preserve assignment errors and simultaneous replacement semantics. If the key changes, probe its successor pair under the same complete predecessor owner. Duplicate rejection precedes an otherwise excess parameter diagnostic, as in ordinary candidate validation. |
| Successful hit DELETE, successful UPDATE or exact miss | Validate parameters and exact successor catalog footprint in ordinary order. Retain the immutable predecessor plus at most one selected original RowId/key and one complete successor row. A miss retains the unchanged source and ordinary logical no-op publication. Its acknowledged current descriptor can carry forward the complete index relation. No existing private state is changed before successful admission. |
| Later private read, subsequent statement or ordinary commit fallback | Materialize the exact logical successor lazily through the retained original directory in encounter order. The selected original must be present at its checked RowId and pair. Replace it with the owned same-identity row or omit an erasure. Retain all other rows in place and verify cardinality. Ordinary mutation/key preparation consumes this reconstruction if needed. |
| Commit with matching actual predecessor | Reuse the existing pair publication planner and exact row/index path copies. The bounded private successor is carried by the private capability. A miss retains its existing descriptor-only logical publication. |
| Latest owner differs | Preserve default table compatibility validation. A changed observed logical table conflicts, including a changed selected or absent key. An admitted unrelated change may force ordinary reconstruction and replacement. No narrower pair row-rebase or group admission is retained. |

The public direct DELETE planner delegates only the same dense exact-pair
predicate shape before expensive scans. Mixed layouts, general predicates
and unsupported assignments preserve their ordinary routes. A complete
checkpoint or canonical construction establishes already validated immutable
records and key mappings; the selected native probe does not confer authority
over a different snapshot. The operation retains ordinary catalog admission,
logical revision, stable RowId high water and transaction failure outcomes.

## Bounds and verification

For N rows, C <= 32 columns, H primary height, D directory height and F native
page slots, admitted private preparation inspects at most two index/record
paths and one row payload. It uses O((H+D+1)F+C+A) work, where A is admitted
assignment visits, O(C+A) transient and O(C) retained values. Its checked I/O
is O(H+D+1) pages. The ordinary fixed predicate work (7N visits) is charged
without scanning N rows; no overflow or excess budget is possible under the
admitted bounds. The schema, catalog and exact predecessor provenance have
their existing costs. A cold unavailable checkpoint may require a complete
checked census before any bounded preparation. A failed attempt can add at
most two bounded point paths before ordinary O(N) row traversal and key
validation. Later private reads or unsupported follow-on writes can pay that
ordinary reconstruction once. Commit path copying retains its existing bounds
and durability ordering. No retained structure grows with N or the number of
unadmitted statements while the selected-row overlay remains unmaterialized.
Ordinary reconstruction retains its existing admitted extent bounds.

Verify exact hits and misses including NULL, both predicate forms, unchanged
and changing keys, duplicate rejection before excess parameters, competing
assignment errors, signed boundaries, private read and mutation after overlay,
rollback, direct and explicit commit, old pinned snapshots, changed-table
conflict, unrelated publication fallback, complete live/reopened cells and
RowIds, and unsupported layout/work admission. Measure private preparation,
cold setup, durable commit, main extent and RSS separately against the exact
prior native source and equivalent reference workload. Keep any cold census
in its actual measured boundary.

The [native pair publication profile](../../../tests/paged_catalog_writer_tests.cpp)
checks the exact duplicate and arithmetic overflow diagnostics against the
ordinary predicate route, including excess parameters, and verifies the
unchanged private state after each failure. It exercises private reconstruction
after a changed key, a later update and insert, reflected and tuple equality,
NULL absence, a pinned predecessor, unrelated publication fallback, a changed
table conflict, the direct public erasure and a complete reopened identity and
cell oracle. The earlier mixed metadata-only layout witness and tight native
absence budget comparisons remain in the same profile.

## Native evidence

The [reopened](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair-results.md)
and [retained-checkpoint](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair-retained-checkpoint-results.md)
profiles each contain 36 accepted observations across the four scales through
one million rows. Their [retained probe](../../../engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair_probe.cpp)
verifies every survivor and its payload outside the measured mutation
intervals. The one-million-row oracle uses disjoint leading-key windows within
public result and work allowances. Both profiles have independently replayed
summaries bound to the exact prior and candidate source and archive identities.

The retained-checkpoint profile explicitly measures and rolls back an absent
mutation before the selected successful mutations. The one-million-row warm
UPDATE and DELETE preparations measured 107.083 and 107.250 µs, and the
checkpoint establishment interval separately measured 480.781 ms. The
reopened profile's first UPDATE includes that cold complete admission and
measured 478.467 ms. Its subsequent DELETE, after acknowledged pair
publication, measured 114.084 µs. The separate warmup interval explicitly
accounts for checkpoint admission. Compared with the exact preceding native
source, the retained one-million-row preparation ratios were 0.0001540 and
0.0001526. The measured selected-row latency remains within a small fixed
range through the maximum logical row limit in this fixed-width profile.

The authoritative first cold reopened SELECT miss remains linear and was
61.764 ms in the one-million-row reopened profile. The native process peak
remained about 14.4 MiB across the measured mutation profiles. These
observations qualify the selected fixed-width predicate and publication paths
under the measured source, setup and complete checkpoint boundaries. Cold
index relations without complete authority, general pair write histories and
finer pair dependency validation retain their ordinary paths and guards.

The later [native census refinement](v3-catalog-census-reuse.md#same-leaf-and-typed-pair-qualification)
keeps that independent cold proof and shares checked adjacent leaf slots
and complete inline pair projection within it. In its separately
replayed [reopened](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-results.md)
and [retained-checkpoint](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/pair-retained-checkpoint-results.md)
profiles, one-million-row cold preparation and checkpoint establishment
take 72.782 and 70.922 ms. Their preceding medians are 475.179 and
474.389 ms. Warm selected preparation retains its bounded behavior,
measuring 97.125 µs for UPDATE and 108.875 µs for DELETE, while the
first unproved reopened SELECT absence still needs a complete directory
confirmation. The new refinement preserves all private mutation
capability and publication guards above.
