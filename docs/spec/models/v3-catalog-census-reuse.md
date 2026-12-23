# Native catalog census with checked index closure

- Status **[I]** for the measured exact native owner and inline BIGINT profile.
- Requirements `GFS-TX-001`, `GFS-STORAGE-001`, `GFS-FINAL-PAGED-HTAP-001`.
- Decision [ADR 0090](../../adr/0090-v3-checked-catalog-census.md).
- Composition [logical catalog accounting](v3-paged-catalog-accounting.md),
  [private checkpoint reuse](v3-private-paged-sql.md),
  [private preparation](v3-concurrent-private-preparation.md) and
  [immutable durable transport](v3-durable-read-overlap.md).

An exact file-backed census still validates the complete reached catalog and
row contents before a new transaction can reuse its logical extent. A
persisted count or an external page checksum by itself cannot establish
membership, schema validity, canonical byte charges or index closure for
untrusted file bytes. The measured native admission path can share completed
page-open work while retaining the existing row/index verification contract.
There is no persistent format, publication, snapshot or recovery change.

## Exact owner and guarded state

The caller holds the existing serialized file authority throughout a
current-root scan, or retains the exact registered epoch under shared file
access. During a reader-overlap window the immutable-root nonintersection
proof protects the reached bytes and stable file health. Callback readers,
recovering memory catalogs, and external-key indexes use ordinary validation.
No cached page crosses a table, file owner, generation or measurement.

For an inline unary BIGINT index, retain at most one checked frame per
active lookup depth. Its immutable image, `PageRef`, file identity and
schema/index binding own the borrowed node view together. Every row still
uses the ordinary checked lookup with the same typed comparator, routed
slot, expected height, inherited lower and upper fences and exact RowId
comparison. A frame hit charges the ordinary logical page-read admission
without repeating its immutable body decode or physical transfer. An absent
or mismatched frame reopens the requested page with the existing checked
reader. A failed optional allocation selects the ordinary scratch frame.
A failed page open retains no view. The complete census and its physical
error outcome remain private until the encompassing measurement succeeds.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Ready, exact native owner | Begin the ordinary metadata and row-directory census. For an admitted unary BIGINT key, initialize an empty checked path and empty coverage observation. | A private measurement. |
| Visit a live row | Check locator, record owner, schema payload and exact primary-key lookup in the existing order. Recognize fully admitted nonnullable BIGINT record carriers through the checked projection decoder. For those without a compound constraint, only the key coordinate, when present, is needed after validating every tag or compact carrier. For an admitted dense BIGINT segment, copy through the existing checked dense cursor. | Exact row charge; any unsupported record carrier takes the ordinary decoder. |
| Checked path observation, first row | Require every selected slot on the path from root to leaf to be the first slot. Retain the checked page, selected ordinal and node size at each visited depth. | Beginning of a complete ordered coverage witness, or permanently decline this optional proof. |
| Checked path observation, next row | Find the first differing slot of the old and new paths. All preceding page/slot coordinates must be identical. At divergence the same checked node advances exactly one slot. Every departing descendant must have reached its last slot and every newly entered descendant must start at its first slot. The depth and immutable node geometry must agree. | An exactly consecutive traversal. Equal, reversed, skipped or unprovable paths permanently decline closure. |
| Finish rows, all ordinary presence and segment checks passed | Require a nonempty coverage witness and the last slot at every depth. Its node openings and inherited fences cover the entire reachable tree. The first path adds its length to the distinct index-node count; each divergence adds precisely the newly entered descendant count. | Complete one-to-one index closure, or ordinary full index walk. |
| Complete coverage | Debit the omitted full walk's exact logical index-node read count before returning its key cardinality. All its checked inline nodes, fences and leaf positions were visited in the row lookups, with identical RowIds. | The ordinary checked key count without a second physical index scan. A read-budget failure uses the existing first diagnostic. |
| Declined coverage | Run the ordinary full index walk after the row census. | The original count, extra-key, fence, reachability or I/O error. Prior observations never authorize omitted checks. |
| Finish or reject | Destroy every private frame and observation. On success retain only the complete logical extent under its existing epoch/cache authority. | Existing success or first reached failure; no new publication or persistent state. |

A successful path observation is recorded only after the ordinary lookup
returns an exact live RowId. A missing key, malformed page or a row-budget
failure still rejects before any extent or coverage can escape. On a valid
first-to-last consecutive path the checked branch order enumerates each
reachable child once. Each visited leaf slot corresponds to one live row
and each live row has an exact checked key/RowId. Strict node ordering and
inherited child fences imply no additional leaf slot can exist without
breaking consecutive coverage. Thus the original final leaf-cardinality
check follows, including height-zero roots and a singleton. An adversarial
extra entry, gap, duplicate or omitted child declines coverage, leaves
row lookup errors authoritative and reaches the ordinary index walk.

A fixed logical BIGINT row charge is exactly `9 * C` canonical bytes and
`C` cells for `C` checked nonnullable BIGINT columns. The admitted width
fits the inline row decoder and logical limits; the schema has no compound
key. A successful projection validates the complete carrier and all tags,
including ordinary tagged, compact signed and narrow signed layouts. Row
or overflow carriers that cannot establish this proof run the complete
decoder in its original encounter order. The segment schema and reached
tile validation remain ordinary checked owners. The canonical charge is
settled after the exact unary index lookup, preserving row/cell limits,
byte-limit order and the full comparison for every actual row. Nullable and
variable-width schemas and compound-key observations keep their original
row callback and deferred constraints.

## Bounds and refinement obligations

For `R` reached live rows, `B` payload bytes, maximum branch depth `H`,
maximum `F` checked slots per index node, and `I` reachable index nodes,
ordinary lookup comparison and page-validation work is at most
`O(R H (F + log(F)))` plus row bytes and the final `O(I F)` verification.
Bounded checked path reuse removes repeated node validation and transfer;
worst-case key order can still miss a frame at every depth. Checked
monotone coverage opens each node once, so its native index I/O is `O(I)`
and comparison/closure work is `O(I F + R H log(F))`. An unsupported or
nonmonotone path adds at most the ordinary final traversal and bounded
coverage comparisons; once declined, no further closure tracking is
necessary. Retained memory is at most `H + 1 <= 33` private page images and
fixed path coordinates, plus existing tree scratch; no allocation depends
on the table cardinality. Fixed-width admission reads `O(B)` source bytes
for required storage checks and assembles no owning `Row` per admitted
inline record. The enclosing scan preserves the existing logical read,
cell, row and byte ceilings independently of physical read reduction.

Verify exact byte, cell and row totals for empty, singleton, sorted and
unsorted BIGINT tables, compact/narrow/ordinary carriers, mixed and
consolidated layouts, current and retained roots, and through the public
first-write path. Cover keys crossing leaf and branch boundaries, reversed
encounter order, skipped/extra entries, wrong RowId, malformed carrier,
actual reached read failure and the original read-budget outcome. Compare
first errors to the ordinary scanner, including a bad row after an earlier
key mismatch. Retain native paired preparation, throughput and RSS
observations. General persisted extent authentication and skipping reached
row payload validation on cold untrusted files remain open.

The implementation reuses the ordinary lookup in `src/storage/paged/primary_index.cpp`
and the native census in `src/catalog/paged_catalog_reader.cpp`. The Release
reader fixtures exercise a two-level index, all three fixed row carriers,
extra first, intervening and last leaf entries, and a competing malformed
row after the first key error. The fault-engine cold writer fixture observes
2,048 rows and four index nodes. The ordinary census requests 4,100 physical
index page reads. The sorted census requests four, and the reverse census
requests eight through the retained ordinary final walk. The corresponding
first SQL statement requests six and ten. Exact lower read-budget rejection,
a newly reached leaf I/O failure and every committed cell are independently
checked. See the [native read witness](../../../engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/cold-census-read-witness.log).

The paired cold writer campaign compares identical ordinary and group/COW
settings at 10,000 and 100,000 rows, one and eight writers, with 64 disjoint
updates and five matched repetitions. Its 100 accepted observations record
all cells after publication and reopen, timing and process metrics. At
100,000 rows and eight grouped writers, the median first-round maximum
preparation falls from 818.365 to 20.378 ms. Complete throughput rises from
69.91 to 544.31 operations/s, against 249.77 for the external reference,
with eight acknowledged generations in both V3 arms. Peak RSS changes from
14.688 to 14.781 MiB. At 10,000 rows and eight writers, first-round
preparation falls from 81.181 to 2.462 ms. The warm singleton preparation
at 100,000 rows rises from 108.250 to 178.750 µs in the group/COW profile;
its complete throughput remains below the reference. The source identity,
independent replay and matched ratios are retained in the
[cold writer report](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/cold-writer-results.md).
