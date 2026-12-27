# V3 checked dense row-page reachability

- Requirements `GFS-STORAGE-001`, `GFS-TX-001` and `GFS-FINAL-PAGED-HTAP-001`.
- Decision [ADR 0106](../../adr/0106-v3-dense-row-reachability.md).
- Composition [page reclamation](v3-page-reclamation.md), [incremental table reachability](v3-incremental-reachability.md), [row values](v3-row-values.md) and [root retirement](v3-root-set-retirement.md).

The authoritative operation is a complete typed graph census of the actual
published allocation boundary. Its result is the exact set of occupied physical
IDs, and its logical work is the number of reached checked page references.
The selected lowest absent addresses, participant horizon, credits and recovery
checks retain the original contract. Every catalog descriptor, schema and reached
row directory page is checked on a fresh table walk. RowId order, live counts,
revision and high-water constraints are checked on every directory entry.

A checked dense row-page witness can survive a path-copy change of the containing
table descriptor. It binds the exclusive file identity, prior admitted generation
and extent, actual qualified record page and schema root, table ID, schema version,
first RowId, common record version and complete slot count. All schema columns
must be nonnullable BIGINT. A witness is learned only when the ordinary checked
page has been read and every slot, from one through its admitted count, has been
reached in ascending order, matched to a live directory entry with consecutive
RowIds and identical version, and verified as a complete inline BIGINT record.
The checked empty projection of the existing canonical inline carrier verifies
all tagged cells, compact lane framing and narrow exceptional lane constraints
without producing values. Every signed BIGINT bit pattern is a valid cell. A
failed inline predicate uses the ordinary allocating decoder in encounter order,
including its byte and overflow rules, and prevents capture of that page.
Unreached or external payloads are never certified speculatively.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Healthy, complete schema on a fresh table traversal | Bind width once for the admitted nonnullable BIGINT schema. | Inline verification eligibility; all other schemas use the complete ordinary decoder. |
| Encounter a record-page transition, no matching witness | Charge/read the existing page and open its actual checked row view. Verify requested RowId, version, slot and record; track a full dense ascending sequence only as those checks succeed. | Original success/error precedence and reached physical marks, optional private capture. |
| Every slot verified inline with one common version and consecutive RowIds | For a table with RowId high-water at least 4,096, retain a bounded entry by actual physical ID in its schema-bound set, with complete qualified page, schema and owner coordinates. | Complete immutable row-page proof; no earlier page or other incarnation is certified. |
| Later row-page transition, exact owner, schema, table and page witness | Re-admit current allocation exclusions, charge exactly one ordinary logical page read and mark that same physical address. Recheck requested slot, RowId and version against the retained dense relation. | Ordinary success or locator corruption without rereading immutable bytes. Insufficient budget or an allocation exclusion replays the ordinary checked reader. |
| Further directory entries naming the same record page | Check each actual ordered directory entry against the retained dense relation. Ordinary repeated access to an already opened page has no extra logical read charge. | Exact locator validity and occupied set; entries outside the proven interval reject as the ordinary locator check. |
| A containing whole-table witness is being captured | Add every successfully replayed page's logical visit and physical ID to its capture, just as on an actual read. | Its independently admitted subgraph remains complete; no omitted page in later table replay. |
| Successful publication reuses any physical address | Erase entries whose row or schema binding names that overwritten address before the new owner adopts the target. | The overwritten incarnation cannot authorize any new read. Unaffected entries may survive catalog or table descriptor path copy. |
| Poison, close, reopen or raw/independent recovery walk | No row-page witness can supply admission across owner lifetimes, or when the ordinary reader acts without the optional maintenance cache. | Original authoritative recovery and physical graph validation. |

A row-page proof excludes every external value or stream because each complete
record independently matched the inline carrier. Therefore the only ordinary
reachable page read removed is the same physical record-page read. The page
already passed the exact table/schema record envelope, slot directory and
record-coordinate checks. The current reader must still reject a wrong row,
version or slot on its actual directory path. Its allocation and read-limit
admission precede the cached locator comparison, preserving the first error.
A previously checked successful immutable read cannot be made to fail solely
by skipping that native read. Exclusive file ownership and the existing physical
reuse invalidation are the trust boundary; fresh reopen independently checks
untrusted file bytes. A capture requires consecutively reached slots and drops
its private proof on any mismatch, malformed value or declined resource budget.
Checking the page is part of the ordinary traversal; capture allocation failure
only declines the optimization.

With R reached graph references, N live rows and C admitted BIGINT columns,
ordinary inline verification costs O(C) tagged cell checks in the generic
carrier, using the existing native tag kernel, or O(1) framing checks in the
compact and narrow carriers. It avoids per-row Value allocation and integer
construction while preserving exact logical admission. Page reuse keeps one
look-up per record-page transition and O(1) per row locator validation, plus
original directory traversal. The lowest-absent census and physical selection
retain their existing bounds. Four schema-bound table sets admit at most 8,192 row-page entries in total;
lookup and insertion cost O(log(1+W)) for W retained entries. A full capacity
declines new IDs in an admitted set. The same physical ID replaces its old
proof, and a different schema of that table or a fifth table retires the
selected bounded set. Erasure of overwritten row IDs visits at most four
ordered maps in O(C log(1+W)) for C reused addresses; schema-root comparison
clears only a set whose checked schema address is reused. Set destruction
is at most W entries and amortized by previously admitted insertions.
The witness retains fixed-size metadata per entry and no borrowed page or row,
with at most one private in-progress witness per table traversal. Failed optional
allocation declines capture. Raw commit and recovery use the exact same logical
graph operation without the resident proof. No persisted ledger, new durable
record, background task or ownership authority is introduced.

Verify exact selected addresses, complete canonical file bytes, changed-table
and unchanged-table proof composition, fresh reopen and malformed locators,
slot count/RowId/version bounds, schema or row-address overwrite invalidation,
unsupported or externally stored cells, exact native read/first-error ordering
and the existing pin, quota and replay/fault witnesses. Compare native Release
cold and repeated changed-table maintenance independently and retain exact
reclaimed counts, durable checkpoint, logical result and RSS boundaries.

## Local native qualification [I]

The [primary paired campaign](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-results.md)
retains 24 observations at 128, 10,000, 100,000 and 999,999 rows with thirty
nonnullable BIGINT columns. Three alternating native Release pairs per scale
start from identical copied checkpointed prior fixtures. Each measurement
includes the successful reclaim and explicit checkpoint. The separate pinned
control checks the earlier exact value and the definite `busy` rejection before
release. Every resulting row and the disjoint payload is verified after reopen.
All matched runs select exactly 255/2/72 credits across the cold, changed-table
and subsequent disjoint phases, with identical canonical final main bytes and
empty WAL.

At 999,999 rows, cold maintenance latency falls from 399.392 to 101.761 ms
(paired ratio 0.255), and the changed-table phase from 375.237 to 44.783 ms
(0.119). Attributed CPU ratios are 0.214 and 0.094, with identical respective
write volumes of 8.023 and 0.066 MiB. Peak RSS changes from 10.359 to 11.750 MiB
and 11.734 to 13.156 MiB in those phases. The retained per-set metadata has a
measured cost of about 1.4 MiB at that extent. The following disjoint phase
measures 14.589→12.653 ms (paired ratio 0.929), with peak RSS
18.969→20.375 MiB. Its complete reconstructed table witness verifies the
continued reuse of the earlier record proof after checking the new
catalog ownership boundary.

At 100,000 rows, cold and same-table paired latency ratios are 0.484 and
0.303; at 10,000 they are 0.844 and 0.821. The 128-row primary cold ratio rises
to 1.310; four further alternating [diagnostic pairs](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-small-results.md)
produce 1.124 median ratio (range 0.828–1.181). The initial magnitude does not recur,
and the small cold median remains higher. Attributed writes are identical in all
seven pairs, user CPU decreases in each, and aggregate system CPU rises. The
128-row same-table diagnostic ratio is 0.919. The existing complete owner and
small unsupported-shape paths remain present. These local medians establish only
the measured native workload and its controls.

The deterministic native [fault-profile read witness](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/dense-reclamation-read-witness.log)
checks exact successor bytes and main reads of 66→18 after an unchanged-table
publication, 72→55 for the changed table, and 77→28 for its reconstructed
whole-table witness. Encoded graph tests preserve the exact locator-corruption
message and read budget on cache hit, retain the first reached budget failure
when replay is declined, and reject a malformed newly reached inline carrier.
The map cap and exact schema/row invalidation are checked independently.
General incremental reachability of directory and index subtrees, persistent
retirement accounting, background maintenance and physical media durability
remain separate obligations.
