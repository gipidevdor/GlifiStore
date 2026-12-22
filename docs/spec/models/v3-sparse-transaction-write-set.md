# Bounded V3 keyed transaction write set

- Requirements GFS-TX-001, GFS-SQL-001 and GFS-FINAL-PAGED-HTAP-001.
- Composition [durable SQL snapshots](v3-durable-sql-snapshots.md),
  [point update](consolidated-bigint-point-update.md),
  [row directory](v3-row-cursor.md) and [primary index](v3_primary_index.md).

The private SQL transaction already owns one immutable checked base
RootEpoch and its exact catalog extent. For an admitted unary, nonnull
BIGINT primary key with at most 32 nonnullable fixed BIGINT columns, a
bounded ordered key map records only differences from that base. Each
table retains at most 256 sparse keys. A statement may prepare up to
that bound minus the previously retained keys; a larger input delegates
to the existing paged staging. This bound is an optional representation
admission, with no new SQL rejection. A
map entry carries the original base RowId if present and its current
owning typed row or absence. An inserted row owns a newly allocated
transaction-private RowId. A deletion retires its live identity; a
subsequent insertion of the same key owns another identity. The private
RowId high water increases at successful insertion and never decreases,
including insert followed by delete in the same transaction. An exact
base hit must match its key, checked source table and qualified owner.
An absence can be reused only from the verified base or the complete
private key edit for that key. The source must have the exact registered
native RootEpoch owner, matching catalog extent and fixed schema byte
and cell counts. The catalog extent is supplied by the existing complete
typed/index verification or transferred after an acknowledged checked
publication under the database's authority. The sparse witness retains
that owner and the full predecessor descriptor; the writer matches both
before using the fast publication path. New schemas
and unsupported layouts retain ordinary private table staging.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Checked base, eligible fixed schema and bounded sparse keys | Bind each statement against the same schema and parameters. Probe a previous private edit first, otherwise use the exact retained base index and row. | The original immutable row, current private row or verified absence. |
| INSERT, new count/RowIds admitted before optional sparse staging | Reuse ordinary insertion expression evaluation and coercion. Retain the incoming rows in a bounded statement-local owner. Only after every incoming row is evaluated, verify uniqueness against the base plus private edits and the incoming set in the ordinary validation phase before final parameter-count settlement. The existing native mutation probe requires a dense RowId witness for segment locators; admission therefore declines a base segment with identity gaps. | The same first logical/constraint failure or complete private insert changes. If a probe's geometry or RowId arithmetic cannot be admitted, use ordinary staging to preserve its error order. |
| DELETE, exact fixed-cost primary equality and no physical segment/prefix transition | Use the ordinary predicate binding, parameter validation and total predicate work debit. A null argument or absent key records the same successful zero-row mutation. A hit removes its live identity. | A checked statement-local deletion or the original logical error. The encounter ordinal is unnecessary for the constant-work deletion and keyed physical erasure. |
| UPDATE, exact primary equality and no key assignment | Apply the ordinary UPDATE binder and replacement evaluator to a checked original row. A dense original RowId domain plus private changes gives the exact current encounter rank; charge the regular prefix, replacement evaluations and suffix in that order. A base-only immutable BIGINT segment can retain its original segment prefix while its row is overlaid. | A checked statement-local replacement or the original first logical error. |
| UPDATE with unproved encounter rank, exact row-backed source, complete work bound | After the ordinary binder, certify each replacement expression as a BIGINT/NULL scalar tree of literal, bound parameter, checked column, unary sign or binary arithmetic. Each checked node incurs exactly one work unit; no text-dependent or variable work is admitted. Require the total bound to fit the statement budget after the full fixed-width equality charge for every live row. Probe the exact qualified key and identity and evaluate replacements in original assignment order, preserving the original row until all replacements succeed. Charge the full predicate work and actual replacement work without deriving an ordinal from the RowId. | Since no predicate or replacement work exhaustion is possible anywhere in the ordinary sequence, the first arithmetic/coercion/constraint failure remains authoritative. Missing and NULL keys charge the full predicate work and skip replacement evaluation. A declined expression, work bound or gapped physical segment delegates to ordinary staging. |
| Successful statement | Settle row/cell/byte footprints from fixed cell width, exact live count and unchanged schema. Admit the ordinary catalog-wide limits. Install all new edit nodes and metadata without a further allocating operation. | The complete new private view. Earlier successful statements survive a later rejected statement. |
| Declined shape or bounded edit admission | Retain the current overlay while streaming the base in RowId order, omitting removed identities, replacing updated rows and appending live new identities in order. Use the existing paged private table owner for a general operation. | Ordinary transformation, first failure and private rollback contract. |
| Read-your-writes requires general encounter traversal | Materialize only the merged logical source into the existing checked paged table buffer; cache that private owner until the next accepted edit. Direct access to a known edited successor row can borrow its exact typed cells. | Exact ordinary order, schema, live RowIds and result rules. |
| Prepare commit | Rebase unchanged table dependencies using the existing serialized authority, verify exact descriptor and source coordinates, and use the existing bounded point paths when the net edit is one update, insert or erase and its layout agrees. A net empty edit still carries the correct high water and successful statement revision. | One private successor or the original admitted failure; no relaxed uniqueness, generation or durability rule. |
| One through 64 unchanged-key replacements without a usable single-point ordinal path, one table, same assigned identities and layout | Rebind every exact key and RowId through the actual current owner in RowId order, retaining the reached old revision and segment witnesses. Pack replacement records through the existing bounded writer. Traverse only the directory branches whose qualified ranges contain an edit, rewrite each reached leaf/ancestor once, validate inherited fences and exclude retained links to displaced directory pages. The original index and segment remain immutable. | One private successor with the original logical identities, untouched exact record/child references and checked replacement coordinates. No fabricated encounter ordinal enters publication. |
| Other multipoint physical edits or unsupported path | The merged private source and ordinary paged replacement remain available. | One ordinary atomic generation and all previous readers remain valid. |

### Bounded fixed-work primary range replacement

A row-only source admitted by the same sparse write set can prepare one
UPDATE on exactly two signed BIGINT primary-key inequalities joined by
AND. Reuse the ordinary predicate and assignment binder and the existing
normalized range recognizer. The assignment targets leave the primary
key unchanged. Normalize the exclusive endpoints with checked signed
successor or predecessor, including the empty interval when an endpoint
cannot have a successor or predecessor. Admit at most 64 candidate integer
keys and at most the available private edit capacity. NULL bounds, other
predicate forms, unproved source geometry and segment layouts keep the
ordinary route.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Bound range over verified immutable source | Count the exact seven expression work units per ordinary row for both reached inequalities and AND. The shared fixed BIGINT assignment proof supplies an upper bound on the debit of the original RHS nodes. Require the total predicate work plus that debit for every possible match to fit the ordinary statement allowance. | Every original ordered work prefix fits, even when the RowId domain has gaps or keys are unordered. A shape or proof decline has no row, work or private edit effect. |
| Prepare bounded candidate set | Probe each representable integer key against the same base and preceding private edits. Retain at most one exact owning row per key. Check its width, all fixed BIGINT values, exact key and admitted RowId. Any declined allocation, physical read or coordinate proof leaves the ordinary source available without evaluation or settlement. | The complete matched row set with no predicate or assignment error reported out of order. |
| Complete candidate ownership | Sort the matched rows by their stable RowId, and prove strict identity order and cardinality within the current live source. Settle the complete fixed predicate debit. Evaluate each selected assignment against the original row, in ordinary assignment and encounter order. Install simultaneous replacements only in its private row. | The first arithmetic, NULL/coercion or other reached assignment failure is unchanged. No skipped comparison or later work debit can exhaust the allowance by the admission proof. |
| Complete evaluation | Perform the ordinary final parameter-count check. Transfer the resulting owned replacements through the same bounded sparse key map and exact row/cell/catalog admission as the single-point operation. | One complete private UPDATE with the original affected row count, or the unchanged earlier view. |
| Commit | Reuse the existing sparse unchanged-key batch directory rewrite when its source and edit extent admit it. A single or empty net change uses the ordinary sparse contract. Larger or unadmitted edits use the complete ordinary replacement. | Same row-only placement, stable identities, retained index, publication, rollback and old-reader behavior. |

The explicit private transaction preparation uses the exact live count
from its qualified source extent. The direct autocommit planner still
uses the ordinary table-scoped UPDATE path, whose validation and first
physical failure can differ from obtaining a complete private catalog
checkpoint. Within the private transaction, the existing general
mutation remains available when the admitted range shape declines.

For an admitted interval with S possible integer keys (S <= 64), at most
M <= S live matches, and the checked index/directory height H and fanout
B, private selection takes O(S·(log K + H·B) + M log(M+1) + M·C + M·A)
work, where A is the bound RHS syntax size. It owns O(M·C + M) cells and
coordinates plus the ordinary assignment scratch, all bounded by the
existing sparse cap, with at most S checked primary paths. Logical work
remains exactly seven units per source row and the original reached RHS
visits. This proof assumes the prior complete checked source and exact
owner, so skipped row payloads need no new validation. A declined attempt
adds at most S point paths and bounded candidate storage before the
ordinary paged scan, preserving its original first SQL or physical error
within that route. No primary range DELETE publication strategy is added
here. Verify signed endpoint overflow/empty bounds, NULL and larger span
fallback, nonmonotone keys and gapped RowIds, simultaneous assignments,
parameter reuse, competing arithmetic and parameter errors, earlier edits,
rollback, old readers and committed reopen against ordinary execution.

Let N be the base live rows, C the fixed cell width in columns, K the
bounded retained key edits, M the bounded incoming rows in a statement,
H the reached index/directory height and B the maximum node fanout.
Private sparse admission and each exact point probe require O(log K +
H·B) checked coordinate work, plus O(C) typed evaluation for the
selected row. Exact rank for an admitted dense original source can be
derived from the at most K deleted/inserted identities without reading
the other N rows. An unproved rank requires an O(A) bounded traversal of
the admitted assignment expression nodes, using at most the ordinary
expression depth of recursion and no retained tree copy. Its total
work bound is 3N + A <= the statement budget. Admission and rejection
use checked remaining-budget subtraction and preserve the ordinary
diagnostic and evaluation path on a declined proof. An insert checks at most M keys in the bounded private
set and base index. The map retains O(K·C) cells and O(K) metadata, with
no table-sized row owner and no native I/O beyond the reached point
paths. A statement-local map owns at most M prepared changes, and
transferring prepared map nodes makes private settlement allocation-free.
For K from one through 64 admitted update rows, actual routed directory nodes T
are bounded by K times the checked height plus one, K(H+1). Rebinding costs at most K
ordinary point paths. After packing replacement records, branch partition,
copying and physical ID membership checks require
O(K·H·B + T·B·(log(K+1) + log(T·B+1))) work. The recursion keeps at most H
heap-owned page images and one bounded child array per level. Retained
record/child links require at most T·B integer IDs for the exact displaced
address exclusion, with no row bytes of other cells. The private writer
uses its existing capped resident pages and staged-image transfer for
the O(T) new directory pages. The complete unchanged primary index and
segment keep their prior references. Worst-case adversarial fanout and
height are independently bounded by the current page codec.
Declined sparse admission and the general reader or commit fallback
retain their original paged O(N·C) scan/materialization work; a failed
speculative shape check adds only bounded private/key work. The
committed format, table dependency conflicts, WAL authority, pinned
epochs and indeterminate outcome are unchanged.

Verify dense/gapped RowIds, missing and present keys, reversed equality,
NULL, insertion duplicates and competing parameter/constraint/work
errors, multiple incoming rows, multiple edits to one key, deletion then
reinsertion, cancelled new rows, read-your-writes and ordinary fallback.
Check statement atomicity, rollback, disjoint-table rebase, same-table
conflict, old pinned readers, sparse point and full-plan reopen
equivalence. Qualify stage and durable publication separately and retain
the actual native paired measurements, including short and unsupported
shapes, before claiming the performance change.
