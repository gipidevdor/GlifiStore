# V3 checked pair publication witness [I]

- Requirements GFS-V3-ROW-OPS-001, GFS-FINAL-PAGED-HTAP-001, GFS-OPT-001.
- Authority [ADR 0101](../../adr/0101-v3-pair-publication-witness.md), [pair refinement](v3-pair-index-refinement.md), [private SQL](v3-private-paged-sql.md), [composition](system-algebra.md).

The admitted pair domain retains the same lexicographic signed order, exact
key-to-live-RowId relation and owner-bound snapshot semantics. This refinement
carries established completeness across preparation and publication. A bare
catalog extent, numeric generation match or unchecked callback is insufficient
proof. Only the exact registered epoch, descriptor and verified cardinality
can authorize reuse of a predecessor relation.

## Authority and transitions

| Event and guard | Action | Outcome |
| --- | --- | --- |
| Canonical full pair-index construction over an immutable private row buffer | Verify every live row and its stable increasing identity through the existing writer, then emit the checked strictly increasing index of the exact source cardinality. A duplicate, failed read, wrong ordinal or incomplete build rejects before publication. | A private pair construction witness containing the actual descriptor and row count, plus the complete inline BIGINT shape fact when it holds. |
| Commit acknowledges the matching actual successor under the writer owner | Publish a bounded array of at most four construction witnesses with the exact registered epoch. A checked single pair path refinement can publish its complete successor relation as well, clearing the canonical directory/record shape fact. Each reader lane can borrow those immutable values under shared file authority. | Current owner proof. Failed publication, unrelated generation or file cannot mint the witness. |
| A private transaction independently measures its checkpoint through the complete checked catalog scan | Retain that provenance as part of the checkpoint. A caller-supplied extent with matching anchor carries cardinality for its separately admitted call but does not confer independent verification. | Independent predecessor authority. |
| First successful complete row-backed SQL transformation selects exactly one pair | Retain its original key and RowId plus successor key for an UPDATE. The ordinary predicate and private uniqueness checks settle first. If the checkpoint was independently measured or the cursor binds an acknowledged construction with matching descriptor and row count, mint a capability for only that selected operation. | An exact predecessor mutation witness. A later successful no-op may carry the same witness; any other private logical change clears it. |
| Plan single pair erasure or replacement | Require the exact current registered epoch, descriptor, predecessor count, selected tuple and RowId, and actual successor count. Check fresh-tail placement admission before expensive remeasurement. An unavailable witness retains the prior complete census for erasure or ordinary replacement for UPDATE. | Checked path preparation or ordinary fallback. A mismatched capability cannot establish a trusted base. |
| Prepare row and index paths | Bind the old pair mapping and full typed record. Resolve the checked directory version. For DELETE, emit the existing tombstone and pair erasure. For UPDATE, check the selected private successor row, canonical inline payload and its exact pair. Same-key UPDATE retains the index; key-changing UPDATE merges the two sorted net edits (remove old mapping, insert distinct new mapping) through the existing sparse primary tree writer for the fixed-width pair domain. | Unpublished row-directory and index successor with all other mappings unchanged. A missing original, occupied new key, invalid version, alias or malformed page rejects. An unsupported branch or inadequate private tail may decline to the complete replacement. |
| Publication | Bind the descriptor and both roots through the one existing transactional authority, including original row identity and current high water. Advance logical data revision once. | Old snapshots remain intact. Failure and indeterminate outcomes retain the existing durable contract. |

A pair erasure has row-backed placement and can reach a predecessor whose
consolidation only recorded a logical prefix. As in the ordinary survivor
rewrite, its successor clears that prefix while retaining every surviving
RowId and version. Retaining the old prefix could exceed the successor live
count and reject a subsequent checked traversal. The full private pair
UPDATE witness is admitted only from a zero original consolidated prefix;
metadata-only UPDATE retains the ordinary transformation and publication
with the resulting cleared prefix.

An independently measured checkpoint binds its complete catalog result to the
retained actual owner, not to an arbitrary later descriptor. To use the faster
pair mutation path the exact witness epoch must still be the current registered
writer epoch and all actual table descriptor/cardinality coordinates must agree.
Even an unrelated intervening publication can decline; the prior conservative
path remains available. No complete successor proof is transferred from a
merely supplied extent or after stale rebase.

## Native negative probe under a complete construction

A complete canonical row-backed pair build with all nonnullable inline BIGINT
cells and no segment has one record and one live locator for every admitted
row, no tombstones, overflow or alternate values, and an index mapping for
every tuple. The full checked index probe precedes any negative shortcut.
For N live rows of C fixed-width columns the ordinary complete directory
confirmation reads at most 2N−1 directory pages (nonempty leaves and at least
two children per branch) and at most N record pages. It visits N locators,
reads records with admitted canonical C*9 bytes, and cumulatively admits
N*C cells and N*C*9 bytes plus the bound schema extent. A terminal native
pair miss may reuse the construction only under its exact registered owner,
unchanged descriptor, current file health and sufficient page, row-visit,
cell and byte allowances for these conservative bounds. The index miss
establishes absence for that canonical complete relation. This consuming terminal cursor has no subsequent traversal or dependent read budget; SQL work is
charged in its existing evaluator. If any admission fails, perform the
ordinary checked confirmation and preserve its first error. Callback readers
never reuse this proof. A lazy reopened owner has no construction witness
until a new complete build is acknowledged. Its first unproved miss remains
linear. For dense inline records the pair verifier can borrow just the two
checked projected coordinates using the existing complete representation
validation, settling the same row/cell/byte charges. All other reached
records retain their owning validation.

## Costs and assurance

For F fixed page slots, index height H and directory height D, one selected
pair mutation copies O((H+D+1)F) native coordinates and O(H+D+1) page images,
with the existing checked alias and sibling costs. A key change has no more
than two sorted index edits. The ordinary full private row transform and
exact uniqueness checks continue to inspect all source rows, with O(N) row
visits and their existing sort/payload costs. The
[bounded pair preparation](v3-bounded-pair-preparation.md) refinement can
instead retain one exact selected row from a fully verified fixed-width
predecessor, with the same logical predicate work and uniqueness outcomes.
A verified capability removes the
extra full catalog census from the successful explicit commit. A failed
fresh-tail admission must occur before optional independent remeasurement;
without a valid capability an admitted erasure may still require that census.
A declined update can add only bounded private path work to its normal
replacement. The capability has constant size per private table; published
construction retention is bounded to four per lane. Canonical first misses
perform the existing O((H+1)F) index validation, O(1) bound admission and no
directory I/O. Unproved misses cost O(N) ordinal and row checks and bounded
scratch, with payload and overflow costs of their ordinary paths.

Verify the direct and explicit pair mutation results, unchanged-key and
cross-leaf key changes, duplicate rejection, cold owner and canonical owner
misses with exact and tighter allowances, legacy/foreign/old owner and
untrusted supplied extent rejection, old snapshot preservation, generation
change fallback, complete reopen census and native bounded writes. No change
to persistent format, synchronization contract or physical media qualification.

The [native catalog writer tests](../../../tests/paged_catalog_writer_tests.cpp)
check the bounded direct and explicit pair DELETE path, same-key UPDATE, key
change across distinct leaf ranges, duplicate rollback, pinned old tuple/payload
and complete reopened survivor oracle. A canonical pair construction fixture
checks exact descriptor and cardinality, inherited lane authority, terminal and
ordinary misses under tight budgets, replay of the ordinary cursor and the
absence of proof after reopening. Existing [pair reader witnesses](../../../tests/paged_catalog_reader_tests.cpp)
retain malformed index, checked gap, native owner and competing error checks.

The metadata-only layout regression checks the actual consolidated prefix on a
row-backed mixed schema, then verifies a direct erasure, its pinned predecessor,
checked tombstone census, exact survivor RowIds and subsequent pair UPDATE.
The [prior reproduction](../../../engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-metadata-prior-regression.log)
and [corrected reproduction](../../../engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-metadata-candidate-regression.log)
retain the original corruption diagnostic and corrected complete survivor
result. The native `paged_pair_publication` profile runs these witnesses in
both integrated Release and thread-sanitized suites.

The [reopened profile](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-results.md)
and [acknowledged-construction profile](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-canonical-results.md)
each retain 27 accepted, independently reconstructed observations. At 100,000
rows the complete construction reduced the canonical first-miss paired latency
ratio to 0.0262. The reopened profile measured durable pair UPDATE and DELETE
ratios of 0.3506 and 0.2730 and a final main extent ratio of 0.5128. Its first
unproved miss and full private mutation preparation were the dominant linear
costs in that campaign. The observations qualify these specific fixed-width
workloads under their measured setup and checkpoint boundaries.
