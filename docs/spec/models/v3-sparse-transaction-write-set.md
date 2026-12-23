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
| One through 64 total unchanged-key replacements without a usable single-point ordinal path, or replacements spanning several tables with unchanged assigned identities and placement in each | Rebind every exact key and RowId through the actual current owner in table-name and RowId order, retaining the reached old revision and segment witnesses. Pack replacement records through the existing bounded writer. Traverse only the directory branches whose qualified ranges contain an edit, rewrite each reached leaf/ancestor once, validate inherited fences and exclude retained links to displaced directory pages. Each original index and segment remains immutable. Stage the changed descriptors and finish one catalog root. | One private successor with the original logical identities, untouched exact record/child references and checked replacement coordinates. No fabricated encounter ordinal enters publication. |
| Bounded physical net edits | Use the structural and mixed path union transitions specified below when their source, count and layout guards agree. | One ordinary atomic generation and all previous readers remain valid. |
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
within that route. The range DELETE transition is specified in the structural batch model below. Verify signed endpoint overflow/empty bounds, NULL and larger span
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
For K from one through 64 admitted update rows across admitted tables, actual routed directory nodes T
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
The multi-table union additionally merges the ordered catalog names and stages
one descriptor per changed table. With M catalog names of at most L bytes this
adds O(M L) name comparison/encoding work and the existing catalog-tree
page bound. A private spanning union retains K coordinate references and
one sequence of bounded page images. A failed sparse limit before arm discards
that complete private union before ordinary reconstruction.
Declined sparse admission and the general reader or commit fallback
retain their original paged O(N·C) scan/materialization work; a failed
speculative shape check adds only bounded private/key work. The
committed format, general table dependency conflicts, WAL authority, pinned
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


### Bounded structural batch publication and primary range erasure

For one checked table and at most 64 distinct net key edits, admit a set
of newly allocated rows and/or deleted original identities. The admitted
schema remains the bounded nonnullable BIGINT schema. The subsequent
composition also admits unchanged-key replacements and same-key
reinsertions with different assigned identities. An unproved layout
keeps ordinary complete replacement. An INSERT
retains the original consolidated logical prefix and its exact segment
binding. A DELETE requires the original row-backed logical layout with
no consolidated prefix, as any ordinary erasure discards that prefix.
The exact checkpoint witness binds the whole predecessor descriptor and
live row count. The successor live count is the checked predecessor
count plus inserted rows minus erased rows. Each inserted RowId belongs
to the transaction-private domain strictly above the predecessor high
water, and each deleted RowId is at or below it. The successor high
water includes any previously issued and canceled private identity.
There is one net change per signed primary key and per stable RowId.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Bounded range predicate over the same row-only immutable source | Bind both inequalities using the ordinary fixed-width predicate binder. Normalize checked signed endpoints to at most 64 possible integer keys and charge the same seven expression visits per live row. Probe each possible key, check width, exact key and identity, and retain at most one matching original row per key. A declined proof or probe failure preserves ordinary execution and diagnostic order. | Exact distinct deleted identity candidates, then ordinary parameter-count settlement and private catalog admission. |
| Checked net structural edit set and exact current predecessor | Rebind every erased original key, identity and row incarnation. Verify every inserted row's checked schema, key, identity and row count. Pack only the new rows in increasing RowId order, using the existing canonical bounded record writer. | Private new record locations and exact tombstones with the successor revision. |
| Directory path union | Route ordered erased identities to the containing paths; route all inserted identities along the rightmost path. Verify every reached page and inherited fence, and reproduce retained live records, segment locators, tombstones and untouched child edges. Replace only the exact erased incarnations with tombstones and append the new identities. Split overflowing fixed-capacity leaves and branches into legal groups. | One private successor directory. The old subtree references retain their exact births. |
| Primary-index path union | Route the ordered signed edit keys using the checked lower fences, including insertions below the former minimum. Merge each reached leaf with its exact additions and removals, proving each claimed absence or existing RowId. Recompute changed minima from its surviving or new entries. Pack overflowing nodes in bounded groups and remove empty leaves/subtrees. A strictly increasing global suffix can fill its left leaf; interior splits and primary branches divide near their midpoint. Collapse a single-child root. A nonroot underfull single-child branch declines to the ordinary writer. | One private successor index preserving exact key uniqueness and identity mapping, including an empty index if the last live row is erased. |
| Completed path unions | Check distinct displaced and retained child coordinates, exclude retained edges into displaced path nodes, install one descriptor with the exact successor high water and layout, and finish the ordinary root-set writer. | Ordinary atomic publication, accounting, rollback, read visibility and redo validation. A declined shape or private physical extent limit discards the candidate and stages the ordinary path. |

The branch/leaf wire codecs, page identities, allocation credit authority,
anchor transitions and WAL protocol are unchanged. No relocated RowId or
intermediate tree state becomes visible. Reuse typed fixed-width index
codecs and the existing shared row packing and directory rewrite. For K
net edits, H the maximum reached directory/index height and B the maximum
fixed node fanout, at most T = O(K(H+1)) nodes are reached. Ordered
leaf merge requires O(TB + K) coordinate visits, before per-node codec
validation. Branch partitions require O(TB log(K+1)) comparisons. Explicit
path and retained-edge physical identity checks cost O(TB log(TB+1))
comparisons. Ordering the edits costs O(K log(K+1)) and packing inserted
rows costs O(K*C) cell work. Erasure rebindings require at most K ordinary
point paths. At most O(T) nodes are rewritten or split, and their page
bytes are owned by the ordinary capped CatalogWriter, with unchanged
spill admission. The reached path coordinate witnesses and heap-owned
scratch are O(TB) integers and O(H) pages respectively. The directory
and index height limits and fixed capacities bound adversarial shapes.
Cold complete-source verification remains the ordinary independent
paged traversal. The
existing complete verified source and exact owner prove the untouched
subtrees, alongside ordinary validation of their retained references.
Unsuccessful speculative physical planning is bounded by these costs and
falls back to the original paged scan, retaining that route's resource
limits. No table-sized per-row auxiliary index is introduced.

Verify empty and dense trees, split leaf and branch boundaries, signed
minimum and maximum keys, nonmonotone key order, gapped RowIds, range
bound variants and missing keys, cancellation and repeated edits, full
erasure, root collapse, old snapshot/read-your-writes, reopen, exact page
extent and atomic fault behavior. Retain the same native comparative
workloads and distinguish private stage, durable publication and total
latency. The ordinary full replacement remains the fallback for
unadmitted geometry, layout or private change sets.


### Composition of all bounded net key edits

The existing admitted point, unchanged-key update batch and structural
batch preserve their implemented contracts. The composed physical edit
set for a single exact predecessor table covers at most 64 distinct
net keys. It admits the mixed UPDATE with structural changes and
same-key reinsertion routes under the reviewed transitions below.
Unadmitted shapes retain the ordinary complete replacement.

A key edit carries the signed key, optional original live RowId and
optional successor's owned typed row with its assigned RowId. At least
one side is present. The private key map determines both sides and retains
the original epoch. Each original RowId belongs to the predecessor
high-water interval and names a live row through the exact primary index.
A successor retaining an original RowId must keep that key and identity.
A newly inserted or reinserted RowId is strictly above the predecessor
high water and at most the transaction's final high water. Canceled new
identities can leave gaps in that allocation interval. Original and
successor RowIds are independently unique among edits. Distinct key
edits must not share an original or current live identity.

The physical change set has at most 2K directory edits, K changed index
mappings and K new records for K admitted net keys. It is composed as
follows.

| Exact original | Exact successor | Directory effects | Primary-index effects |
| --- | --- | --- | --- |
| Absent | New RowId | Append new record locator. | Insert absent key and new identity. |
| Present | Absent | Replace original incarnation with successor tombstone. | Remove exact original mapping. |
| Present | Same RowId | Replace original incarnation with a new record locator. | Retain exact original mapping. |
| Present | Different new RowId | Replace original incarnation with successor tombstone and append new record locator. | Replace exact original key mapping with the new identity. |

A same-key reinsertion preserves live cardinality and changes identity.
Its original locator is retired even if the new typed cells compare
equal. If a privately inserted identity is later removed, the net map
can omit it while the successor high water still reflects the issued
identity. A wholly empty net change keeps the existing successful
metadata-only generation. The net live count is predecessor live count
minus the number of original-only keys plus the number of successor-only
keys. Check those independent operands before addition. The number of
directory tombstones is the number of removed original identities, not
a decrement derived solely from live count. No key change can reuse an
old RowId through a different key edit.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Exact checked changed table, admitted bounded private key set and full schema witness | Classify all edits. Sort the original identity and new identity coordinates. Compare predecessor and successor high-water and exact live counts; retain only typed cells owned by the private write set. Delegate unsupported schema, unproved source or over-cap shape to the existing complete replacement. | A complete disjoint bounded edit set with no file mutation. |
| Original side present | Rebind the exact key, RowId, version and row/segment incarnation through the actual current predecessor owner in ascending RowId order. | Checked original locator, or ordinary pre-arm error. No original absence is silently inferred. |
| Preserve placement | Admit the exact unchanged segment extent and logical prefix. A structural retirement, including same-key reinsertion, requires row-only layout with no consolidated logical prefix. A replacement of an existing segment identity can retain the ordinary checked overlay proof. Pure new inserts preserve the previous prefix. | The original segment reference remains valid when admitted. Any prefix-demoting edit delegates to ordinary preparation. |
| Owning candidate | Form ordered directory replacements for all old identities and append new identities. Sort all replacement record sources by their destination RowId. Use the existing record packer, advancing over the directory edits that are tombstones, checking each emitted record against its exact non-tombstone destination. | Every new RowId/version/location and every original successor tombstone are bound once. |
| Directory path union | Use the existing bounded directory union rewrite and fresh right-edge splits over at most 2K edits. Check inherited fences, original version/location and retained/displaced physical page identities. | One private successor directory. |
| Changed-index path union | Omit unchanged identity mappings from the edit span. Merge the remaining ordered signed keys through checked leaves and branches. The insert action requires absence; removal and replacement both require the original exact RowId before accepting the new mapping. | One successor index, or the unchanged exact root if every mapping was retained. |
| Complete candidate | Use the existing single descriptor mutation and root finishing authority. The ordinary private writer applies its page-credit and WAL extent bounds. | Atomic acknowledged generation or ordinary checked failure. No intermediate tree or replacement record becomes visible. |

Current nonroot one-child branch rejection still delegates to the ordinary
writer. That fallback must use the exact latest checked private merged
source, including every replaced identity and reinserted row. A future
sibling redistribution strategy requires a further explicit witness:
before encoding a changed branch that has only one child, retain its
private child group and check one adjacent same-height sibling in the
parent. Merge or redistribute the two child arrays, encode legal groups
and replace the two edges together. Do not first emit a deficient branch
or a sibling image destined to become unreachable. The parent must admit
the reached sibling's inherited bounds, role, owner and distinctness and
the complete changed child groups. If this witness cannot be formed,
the existing bounded speculative attempt and full replacement remain
available.

For K <= 64 keys, H maximum checked tree height, B fixed maximum fanout
and C <= 32 columns, at most 2K directory paths and K changed index
paths are reached. At most K complete original rows and K successor rows
are read or owned, with O(KC) private cell work and ownership. Ordering
the coordinate edit arrays costs O(K log(K+1)). The existing union
proofs bound T = O(K(H+1)) reached nodes, O(TB log(TB+1)) coordinate
comparison and retained-edge work, O(T) new directory/index images and
bounded record pages for K fixed-width payloads. Row-level original
rebindings retain their ordinary point-path I/O. The writer's admitted
resident/spill limit and old epoch horizon continue to bound image
ownership. If a plan declines for a bound or underfull sibling, the
bounded failed path plus the ordinary complete replacement determine
worst-case work and I/O. No additional persistent coordination table or
wire representation is introduced.

Verify the sixteen pairwise combinations of the four nonempty edit
categories on distinct keys, repeated edits, original delete/reinsert
with identical and different values, privately canceled RowIds, mixed
signed min/max keys, exact original and successor identities, retained
unchanged index root on update-only, alias and fence rejection, empty
root, split and collapse, over-cap fallback, catalog limit arithmetic,
same-table conflicts and retained old snapshots. Apply the actual
ordinary SQL and physical first-error oracle, rollback and complete
redo recovery with a mixed structural/update set. Measure private
statement time and durable commit independently across row-only and
declined physical-prefix layouts against the preceding source.
