# Private paged durable SQL transactions

- Status **[I]**
- Requirements `GFS-SQL-001`, `GFS-TX-001` and `GFS-FINAL-PAGED-HTAP-001`.
- Decision [ADR 0064](../../adr/0064-v3-private-paged-sql.md).
- Composition [checked row cursors](v3-paged-table-read.md),
  [canonical catalog accounting](v3-paged-catalog-accounting.md),
  [strict key preservation](v3-private-key-preservation.md),
  [table dependencies](concurrent-table-writers.md) and
  [private WAL staging](v3-private-commit-staging.md).

An active durable transaction owns a retained epoch, its bounded table
dependencies, and at most one acknowledged private row owner per changed
table. A complete row owner consists of checked frames, stable live RowIds,
logical layout coordinates, and an indexed ordinal directory. A sparse owner
keeps bounded checked keyed edits over its pinned checkpoint, or a retained
row placement for physical-only preparation. Unlinked scratch
has no authority over the database file. Old values read from the retained
epoch have the same schema and ordering as normal V3 cursor input.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Active, resolve a table | Prefer an acknowledged private owner for the exact name. Otherwise bind the retained base root. Capture the ordinary observed-table dependencies. | One immutable statement input with exact live order. |
| Prepare a statement | Use the ordinary type, NULL, expression, parameter and work rules. Stage at most one candidate for the selected table. Verify key uniqueness and settle row geometry, canonical bytes and cells before installing it. | A complete private successor, or failure with the prior view still usable. |
| Read after a private change | Resolve every named source through the same transaction view, including nested and correlated operands. Techniques tied to the old physical source require their own current witness. | A completed result with ordinary encounter order and ownership. |
| Commit with changes | Serialize the file. Compare the observed identities and revisions with the latest root and check the merged accounting. Allocate the final destination addresses and stage one successor for all changed tables. | A complete private WAL plan or conflict and rollback. |
| Arm and install | Use existing V3 WAL, synchronization and recovery authorities. Transfer the prepared canonical prefixes using the current table identities and the writer's deterministic assignment for newly created names. Release the transaction after the terminal outcome. | One acknowledgement for all changes, with accounting owned by the successor anchor, or an indeterminate outcome for the existing poison contract. |
| Roll back or close | Release the private owners and pinned root. | No database bytes or published state change. |

## Exact-owner catalog admission in private commit planning

The completed private checkpoint can supply the checked name, descriptor and
table-id inventory to ordinary replacement planning. Only the working
catalog can lend it synchronously. Its producing epoch must equal the
current registered epoch by object address and shared ownership, under
serialized writer access. The initial file-health, current root, write-count,
credit profile and generation guards still run first. A stale base, independent
raw planner or absent proof uses the existing complete metadata read.

A successful checkpoint validated every catalog binding under the native
schema byte budget, which fits the replacement planner's bound. The current
owner keeps the same inventory immutable through plan completion. The
borrow replaces only the redundant whole-catalog read. Existing touched
schema validation, row witnesses, capacity checks, logical charges,
first reached diagnostics, publication and physical image validation remain
authoritative. A fault at an omitted repeat read is unreachable. I/O errors
on a required read remain ordinary pre-arm errors. No callback or successor
can extend the borrow beyond the serialized call. There is no new cache,
snapshot, allocation or retained state.

For T tables and S admitted catalog bytes, a hit avoids the second O(T+S)
metadata traversal with constant auxiliary space. Accounting and changed
table work keep their original bounds. Check two-table point commits under
a native read observer. An unrelated descriptor must be read during initial
admission, skipped during exact-owner planning, and consulted again on a
changed-generation rebase. Verify exact post-commit values after reopen
and preserve failed-input behavior on cold admission.

## Borrowed checked pair lanes [I]

Before any index comparison, bind the same immutable directory run, density
witness, exact schema projection, typed carrier checks and byte budget as the
materializing projection. A declined run uses the ordinary scalar retry at
its first locator. Success yields either checked signed cells in the original
bounded scratch or immutable compact records under the row-page owner.
Borrow only during the synchronous table scan. Index transfers use their own
page owners. No slot accessor, row reference or scratch view survives the
visit, including early abort and scalar fallback within the admitted run.

Visit lane i and key component j through the admitted reader only when
i < row count and j < 2. Component order follows the index binding, including
reversed ordinals. Compact coordinates sign-extend exactly as in the
ordinary decoder. A successor prefix starting at lane i sees its own
relative lane zero. A declined match consumes no row. A failed membership,
charge or slot proof returns the same first scalar failure and invalidates
the measurement. The decoded path and the borrowed path must compare the
same coordinates, preserve extent and live counts, and end with the same
coverage outcome.

Retain O(N + B) work for N rows and B input bytes and the original bounded
two-key scratch. An admitted compact run avoids storing and reloading 2N
temporary coordinates, with no change to physical or logical I/O. Irregular
input retains the decoded route and its scalar retry bound. Compare both
orders at negative, positive and extreme BIGINT coordinates, short limits,
local inversions, a mismapped RowId and a later invalid carrier.

## Consecutive checked leaf batches [I]

After an individually admitted first key, a complete cached successor path
owns one immutable sorted leaf. Compare a checked run prefix to the next
slots of that same leaf. Each exact inline key and matching RowId implies
the ordinary checked lookup through the same inherited branch bounds.
Slot equality alone gives no authority. Stop before a mismatch, shape
decline, leaf end, owner change or input end. Retain all original fallback
lookups, including omitted or incorrectly associated live keys.

Limit comparison by the number of complete paths admitted by the remaining
logical page budget. Before advancing a nonempty prefix of P matches, require
room for all P fixed row, byte and cell admissions and P times the checked
depth of logical reads. Shorten P to the smallest of these allowances.
Resume ordinary settlement at the first unconsumed row if no further
complete debit fits. A partial admission exhausts at least one allowance,
so no live successor can repeat an uncharged scan of the same suffix.
Optional admission does not mutate counts until both charges are guaranteed. An admitted prefix
advances the prior path ordinal by P, preserves every inherited coordinate,
and observes the same strict tuple order as the scalar loop because the
checked leaf is strictly increasing and the preceding hit is its immediate
predecessor. Only the original final complete path witness may discharge
the complete index walk. Failures never share a prefix as a completed proof.

Over R rows in A matching prefixes, read and compare all R key/identity
witnesses, with O(A) total callback admissions instead of O(R) for those
prefixes. Bound a prefix by the smaller of one directory run and one
remaining index leaf. With disordered or sparse input the fallback retains
the ordinary search bound and diagnostic order, plus at most one extra
key comparison for each rejected start. No new I/O, allocation, retained
state or cross-table reuse is required. Exercise a key inversion, a later
bad payload following a wrong mapping, exact and short work budgets, and
coverage crossing a leaf boundary.


### Local successor after a directory inversion [I]

The ordered coverage certificate and the last individually verified
observation answer separate questions. Coverage starts at the leftmost
slot and can only decline. Failure of its cross-leaf successor check, the
first slot guard or page accounting makes that decline permanent. Only the
ordinary full directory census can then settle global index coverage.

Under the same exclusive immutable owner, an exact positive descent still
identifies one checked leaf and every ancestor of that specific key. A
matching next slot in that leaf is inside the same checked separator window
regardless of the current traversal's starting ordinal. After a successful
typed key and exact RowId check, remember only that path for the next local
candidate. An incomplete frame, changed depth, key mismatch, missing row,
unavailable allocation or page boundary falls back to the full descent.
No local hit restores the declined coverage flag or increases its page count.
In particular a tail ending at the last slot after an inversion is insufficient.

Charge every omitted cached read and authoritative row in the same order and
under the same budget as a checked ordered run. Keep the ordinary full-index
check after disorder, including corrupted trailing branches. For N entries,
height H, L fresh descents including declines and S accepted inline successors,
this takes O(LH + S) bounded-word comparisons plus reached page decoding,
retains O(H) slots in existing checked frames and uses the same logical I/O.
Alternating disjoint leaves still cost O(NH). Exercise an inversion followed
by a large consecutive suffix, a wrong RowId there and full coverage at an
exact read budget and one fewer. Keep the late record error behind the
first wrong key.

## Bounded directory runs in the indexed BIGINT census [I]

The native census of an inline immutable two-BIGINT primary index may
project both key coordinates from a dense record run inside one checked
directory leaf. Require full table bounds, a common row page and checked
consecutive RowIds, versions and slots. Only a schema of admitted fixed
BIGINT columns without a segment qualifies. Open the first required record
page in the ordinary scratch owner. Inspect at most the directory leaf
capacity and publish no row outcome during speculative projection.

The run decoder must validate every reached slot witness, record tag, width
and row byte limit. On any shape decline or bad slot, replay the entire run
through ordinary row visits on that same page before advancing. An earlier
incorrect index mapping or exhausted logical allowance must still win over
a later malformed record. A failed first page read propagates immediately.
For an admitted run, charge the original point lookup, exact RowId match,
compound order observation, live count and extent callback in RowId order.
The existing complete coverage proof or full index walk remains mandatory.
No evidence crosses epochs. Tombstones, directory gaps, irregular records,
callbacks and direct recovery retain their ordinary transitions.

For N rows in R runs and B bytes of input, projection and replay cost
O(N + B), with at most one failed projection per run, bounded scratch of
two signed words per directory slot and the same page transfers. Dense
admission avoids constructing N directory variants and rechecking the
same schema projection per row. Every live record still requires inspection.
Verify both key orders, a short final run, limited logical reads, and an
earlier wrong RowId followed by a malformed payload against scalar visits.

## Open inventory consumed by the first private census [I]

Before admitting the first durable reader, native open validates the catalog
names, schema bindings and descriptors. The ordinary open schema limit of
64 MiB fits the private 320 MiB limit. For at most 128 names with at most
16 KiB of combined text, move that inventory into the empty checkpoint slot
under its exact weak root owner. This proves metadata only. It authorizes
neither a row count, a key absence, a page reuse nor a supplied extent.

Under the ordinary checkpoint gate, only an independent measurement of the
same registered epoch, with equal address and shared control block and a
healthy file, may consume the inventory. Move it out once. Reopen, expired
or different owner, caller accounting or unavailable evidence follows the
ordinary admission. Discard any remaining inventory on checkpoint replacement.
The complete native census still checks every reached descriptor and schema,
authoritative row and index, the identity sequence and deferred compound keys.
The omitted preliminary metadata reads alone can no longer fail. A failure
in the required census installs no witness and a retry starts with ordinary
admission. Transaction rollback retains only a successfully checked base.

For T tables and S schema bytes this removes one O(T + S) metadata pass
from cold private preparation with an O(1) transfer, bounded O(T + names)
retention, no new allocation at open and no retained root pin. A miss or
failed optional transfer leaves the full scan cost unchanged. The row census
remains linear in reached rows plus index work. In the native writer fault
fixture, count reads of an unrelated descriptor during the first UPDATE,
inject a failure at its remaining mandatory read, retry, and check a changed
generation on rebase.

## Checked checkpoint reuse

Each database may retain one immutable transaction checkpoint under the
file gate and the checkpoint-cache admission described by
[concurrent private preparation](v3-concurrent-private-preparation.md). The checkpoint
owns the complete admitted catalog metadata and its accounting extent.
It associates them with the exact file-issued epoch through a weak owner
reference and holds no additional snapshot pin. Private transactions
share that checkpoint while independently owning their mutable changes.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Empty cache, different epoch/control block, unsupported or larger metadata | Run the ordinary metadata read, validate the supplied exact accounting extent or measure the retained catalog and verify deferred compound constraints. | A complete checkpoint or its original first failure. |
| Complete successful checkpoint, at most 128 table references and 16 KiB of admitted names | Retain the immutable checkpoint. Record whether the extent and compound constraints were independently measured during this admission. | Optional witness, without a new epoch owner or publication. |
| Exact registered epoch and matching supplied extent, or independently measured complete checkpoint when no matching extent is supplied | Check the actual file's health, then share the existing immutable checkpoint. | Identical metadata, identities, accounting and compound-key admission. No private mutable state is reused. |
| Invalid source owner, extent mismatch, or incompatible evidence | Run the ordinary admission. | Same diagnostic precedence and no new cache hit. |

The native SQL caller supplies the same fixed metadata and schema budget
on every checkpoint admission. A caller-provided extent can participate
only when its complete anchor, totals and ordered table entries equal the
retained extent. A witness that depended on an admitted supplied extent
cannot upgrade an absent or stale extent to a complete measurement.
The independent measurement path uses the bounded [native census](v3-catalog-census-reuse.md)
for admitted inline keys and finishes its compound key checks before
retention. An unhealthy file rejects at the native health boundary.
Reopened files and callback owners cannot borrow a previous file's
witness. Retaining an immutable checkpoint uses the same native ownership
and stable-byte authority as the checked table binding. No mutable catalog,
private row or commit outcome is retained by it.

For `T` table references, `B` name bytes and `R` rows reached by the
ordinary census, a hit with supplied extent checks `O(T)` accounting
entries and shares the existing checkpoint in constant additional space.
A hit on independent measurement avoids metadata I/O and the complete
`O(R)` census and deferred-key work. A miss retains the existing admission
and I/O bounds. The single cache entry retains at most 128 table records
and 16 KiB of names; larger admitted catalogs are owned only by their
ordinary transactions. An old transaction's shared checkpoint survives
replacement of the cache entry and never transfers to a different epoch.

Each new record is encoded after width, identity and quota admission. RowId
counts are independent of live row ordinals and include independently checked
high-water values. Previously successful statements survive a later rejection.
Before a successful statement replaces its prior owner, the new complete
owner can coexist with that prior owner and the committed base. A durable
commit assigns final TableIds, PageRefs and generations using one authority.

For `R` logical rows and `B` encoded bytes in a changed table, a complete
rebuild reads and writes `O(R+B)` data before key verification. Key comparison
and index preparation have their own bounded page and comparison costs. The
streaming owner retains a fixed frame directory prefix, bounded page windows
and the active row. One currently evaluating statement can own a second
private copy of its changed table. Checked row, cell, byte, observed-table and
WAL limits continue to apply. A known singleton or otherwise admitted fast
path may use shared old locators when its old-to-new witness proves the same
logical result, diagnostic order and durable publication.

## Checked positional BIGINT append

The private table extension can reuse the ordinary positional-argument
admission for complete VALUES rows with a fixed-width nonnullable BIGINT
schema. It borrows the caller's parameters only during the synchronous
statement. It uses the same canonical private row framing as the ordinary
owning-row append and the existing append checkpoint and key verifier.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Active private prefix, validated arguments, admitted row/cell/RowId extent, exact inline-width BIGINT schema and typed sink | Check the complete statement's natural column order, every expression's exact sequential parameter coordinate, every parameter alternative and the total expression-work bound before staging. | Exact positional batch or the unchanged ordinary evaluator. |
| Admitted batch, next row | Copy the already checked native values into one bounded row scratch. Charge the row's canonical byte extent and identity in the ordinary sequence. Transfer through the typed sink under the common deferred staging-error rule. | One private row acknowledged, or the first deferred staging failure. |
| End of admitted batch | Settle the entire parameter count, use the existing key verifier and catalog extent admission, then acknowledge the append checkpoint. | Exact typed and ordered private successor or the same rejection and restored prefix. |
| Admission declines, including competing row/cell limits, bad argument type or position, explicit columns, unsupported schema or work bound | Run the ordinary evaluator from the unchanged prefix. | The ordinary first diagnostic and state. |

Every admitted expression is a parameter leaf with exactly one work unit.
Natural ordinal placement maps each finite signed BIGINT to a matching
column; no cast, NULL decision, text allocation or other evaluation can
fail after this admission. The batch proof is speculative and commits no
SQL work or state before success. On the typed route the total original
work and parameter count fit and no subsequent expression evaluation needs
their remaining allowance. Catalog byte arithmetic, row ordering, key
uniqueness, semantic checks before deferred transfer failure and rollback
remain in the shared path. The borrowed row scratch cannot outlive one
sink invocation. For B rows of C columns, the admission and copying cost
O(BC) time and the fixed inline-width cap bounds scratch to O(C) native
cells. The paged row owner consumes the same canonical encoded bytes and
the same bounded private storage; there is no batch-sized copy of values.
If the proof declines, its at most O(BC) work precedes the already bounded
ordinary evaluation without publishing a prefix. Verify exact signed
values, multiple rows, row and cell caps, wrong types, missing and surplus
parameters, key errors and a deferred sink failure.

## Ordinary dense consolidation preparation

For an eligible all-BIGINT nonnullable schema, the ordinary consolidation
route constructs its same private replacement owner from the checked cursor's
[dense input](v3-private-sql-rows.md#checked-dense-input-to-the-private-row-owner).
The private frame and its locator are acknowledged in encounter order.
After the complete stage succeeds the ordinary key verifier can use a
checked single-cell reader on this exact immutable private owner for a
unary BIGINT key. It checks the complete reached spool frame, its RowId,
degree and tags, then returns only the selected typed key. A declined
stream provides the original ordinary row from the same checked frame.
The existing key column validation and ordering law still govern. Equality
before the first inversion yields the original duplicate diagnostic at
that ordinal. At the first inversion, the ordinary bounded external sort
replays the same key reader in the same source ordinal order and detects
duplicates with its original run and merge rules. Compound keys and other
schemas retain the ordinary full-row reader. The strict sequence does not
allocate a row or a key vector per reached key. It still reads every frame
reached by the ordinary strict scan. Work and scratch extent retain the
ordinary bounds, including the prefix replay on inversion.
The same reader can extend an existing strict append witness on that owner.
It resumes at the previous final ordinal or the beginning of an empty
prefix and checks the appended tail in order. Equality or inversion declines
this extension and requests the ordinary complete uniqueness proof. The
position and validity of the acknowledged prefix remain under the existing
append checkpoint contract.

## Bounded keyed mutations and checked point ownership

The [bounded keyed write set](v3-sparse-transaction-write-set.md) defines
admission and settlement for supported insertions, updates and deletions,
including exact dense ranks, admitted rank-independent update evaluation
and checked directory path copying. The private owner retains net edits and
can stream its merged view into the ordinary paged row owner whenever
an unadmitted mutation or general traversal needs it. Unsupported shapes
retain the existing bounded complete transformation. The retained physical
placement owner still follows the separate consolidation contract.

The sparse probe can borrow the descriptor and schema already bound by the
statement's native cursor. The cursor and private checkpoint retain the same
file and epoch. The bound schema has at most 32 non-null BIGINT columns. Even
at maximum name lengths, its encoded definition fits the 64 MiB point schema
budget. The cursor accounts for the catalog, name, descriptor and schema page
reads when it binds. The independent 65,536-request mutation probe debits
this same prefix before following the actual index, directory and record.
The first physical call checks file health and the checked point reader
accounts for requests to the actual pages. Small, empty and absent-key queries
keep their existing SQL binding, predicate charge and mutation outcomes.

The shared point reader returns an owning row only after checking the exact
stored key. The sparse probe also compares the bound descriptor with the
transaction checkpoint and checks that any segment locator's ordinal is
the dense RowId minus one. Its index read stays independent of the ordinary
cursor's traversal state. The logical work and row-byte budgets remain
separate. Skipping the already checked metadata saves one traversal of the
name and schema paths and one schema decode, without increasing retained
space or changing the ordinary route. The shared file gate and private lane admission protect the whole
statement. Independent low-level or compatibility calls still use their
ordinary point-reader admission.

An initial UPDATE of a committed table may use the existing bounded
[native table binding](v3-paged-table-read.md) cache. The private
transaction retains its exact epoch and serializes the cursor under the
same file authority as scalar SELECT. Binding checks the actual registered
epoch owner, schema allowance and table name. The cursor debits the
previously measured metadata requests, checks current file health and
borrows the immutable schema through a retained binding owner. An absent
entry performs ordinary binding and can remember its checked metadata.
Each four-entry lane cache bounds retained schemas for reads and initial
mutations. A request using an older pinned epoch may only use its own entry.
Private table overrides keep their own metadata. A rejected statement
discards its private candidate while the independent immutable binding can
remain available to the matching epoch.

The same native binding may retain one checked indexed BIGINT hit from an
ordinary SELECT. A sparse UPDATE can borrow its exact RowId, segment
location and owning row values only when the independent mutation page and
byte allowances cover the witnessed requests and fixed-width cells. The
mutation still checks file health, descriptor equality and dense ordinal
geometry at their ordinary positions. Its parameter binding, old-row
expression evaluation, predicate charges, private replacement and error
order remain unchanged. Other keys and tighter allowances use the original
point probe. Pinned predecessors retain their own binding and cannot
borrow a successor's witness.

### Bounded inline TEXT payload replacements [I]

See `try_stage_sparse_write` and `plan_commit` in
`src/core/paged_transaction.cpp`, and `stage_sparse_update_table` in
`src/catalog/paged_catalog_writer.cpp`.

Extend the exact singleton admission below to successive UPDATE statements
on distinct keys of the same table, up to 64 retained keys per table.
Each new coordinate must pass the original base probe, rank and inline
checks. Repeated assignments read the private successor and retain the
first original identity. At capacity, only an existing coordinate may
continue. A miss, uncertain rank, unsupported operation or oversized old
or new value delegates to the ordinary merged source. Evaluate expressions
in statement order and settle the checked difference in bytes against the
latest private footprint before accepting each statement. A failed
statement preserves earlier edits. Rollback releases the whole overlay.

Keep the singleton point planner. At commit, lend only final values with
unchanged keys and RowIds to the existing replacement union, capped at
64 total across tables. Visit tables by name and edits by RowId, rebind
each original through the latest admitted predecessor, pack inline typed
records, and copy the union of affected directory paths once. Keep the
index and placement. A physical decline or oversized union retains the
ordinary streamed replacement. No structural TEXT edits, row-level
conflict relaxation or new durability state enter this route. Read or
geometry errors abort private planning before the WAL is armed.

For K retained replacements, H checked index and directory depth and B
retained payload bytes, the private map costs O(K+B) with B at most
1024K. Per hit, add O(log(K+1)+K) lookup and ordinal work to the checked
probe and expression costs. Publication sorts O(K log(K+1)) and charges
O(K H) checked path visits plus encoding and catalog preparation. At most
K record pages and O(K H) directory pages precede catalog publication.
A declined attempt adds that private work to ordinary reconstruction,
full row traversal, key verification and replacement. Verify both column
orders, private reads between edits, lengths 0/1023/1024/1025 and embedded
zeroes, misses, same-key repetition, 64/65 distinct edits, conflicting
revisions, rollback, reopen, first errors and interrupted publication.
Native verification is pending.

### Exact inline TEXT payload replacement [I]

The following describes the original singleton route. The bounded extension
above relaxes only its restriction to the same private key.

Enter only on the exact retained base checkpoint, a row-only two-column
table with one nonnullable BIGINT primary column and one nonnullable TEXT
payload, no compound key or segment, an exact encounter rank and a single
UPDATE targeting that payload per statement. Borrow a previous private
edit when it covers the same identity. The one admitted indexed equality
uses the checked original owner, matching directory and record locator,
matching typed key, live RowId and ordinary rank. An absent key declines
to ordinary statement traversal. A rejected or unsupported speculative
probe installs nothing. Other keys beyond the bounded capacity, ranges,
inserts, deletes, primary assignments, storage or rank uncertainty, and
out-of-line values use the ordinary private source.

Bind the original parameters and assignment with the public evaluator.
Retain equality work through the hit, assignment evaluation on the old
version, suffix work and parameter-count order. Check that the selected
old and replacement payloads are complete inline TEXT. Derive the original
body from the exact per-table extent minus its measured header. A nonnull
TEXT cell has constant tag and length fields, so subtract the old payload
length once and add the successor length with checked arithmetic. Preserve
cell count, live count, RowId, high water, layout and key. Admit catalog
limits before accepting the staged entry. Decline or error leaves any
earlier statement unchanged. The accepted singleton has an exact predecessor
witness and a checked point replacement. Preserve ordinary table revision
dependencies and exclude fixed-width batch publication and row rebase.

The cold census and ordinary fallback keep their current costs. On a
retained checkpoint this adds one checked indexed probe, one exact rank
when needed and O(B) payload work and storage for the reached inline bytes
B. The native lookup retains its existing admitted page limits and any
ordinary fallback adds the bounded attempt. Earlier private edits to that
same key supply their checked current owner. Traversing the private table
later can still require the complete bounded reconstruction. Exercise both
column orders, length changes, miss, NULL assignment, repeated edits, stale
generation conflict, private visibility, rollback, overflow fallback and
reopen. Check the original SQL work and first failing assignment independently
of physical page requests.

With `N` checked rows of width `C`, staging a singleton sparse replacement
reads the checked index and row paths and allocates `O(C)` payload, plus
ordinary binding state. Its equality predicate charge remains `3N`,
separate from physical reads. The keyed write-set model bounds multi-edit
preparation and copying. A later general traversal adds the complete bounded row
stream in `O(NC)` work and scratch plus the ordinary key proof if required
by the writer. Preparation failure cannot publish an owner or partially
modify a previous statement. Deferred device read failures in rows outside
the initial point path remain observable when a later request reaches them.

Verify typed multi-statement read-your-writes, failed statement preservation,
rollback, old snapshots, mixed layouts, concurrent disjoint rebase, same-table
conflict, limit and overflow diagnostics and exact whole-candidate WAL replay.

## Reusing an independent census for the next current writer [I]

Before a direct keyless append or CREATE, the exclusive writer may promote
an independently measured checkpoint to current canonical accounting.
This is the exact current-file measurement contract. A private transaction's
ability to tolerate deferred key-order checks alone cannot authorize it.

| State and guard | Action | Result |
| --- | --- | --- |
| Missing current extent, healthy exact registered native root, matching immutable checkpoint | Require the same address and shared ownership of the published epoch, its entire anchor, independent measurement, equal metadata and extent table identities, and the complete logical page charge within the ordinary file cap. Each compound constraint must have an admitted physical primary index or a strict encounter-order proof. | Borrow only the acknowledged base extent under the writer and exclusive file gate. |
| Eligible witness | Copy its checked table extents into the writer's separate optional owner before planning. | No mutable alias to a transaction, uncommitted row or SQL result. Allocation rejection cannot publish a partial accounting vector. |
| Unsupported shape, excessive charge, supplied extent, expired or changed owner | Use the existing current-file scan and ordinary recovery fallback. | Preserve limit and first corruption diagnostics. An unopened or reopened database has no retained evidence from a different owner. |

Both scans use the same schema and value limits and primary-key checks.
The private path can establish compound uniqueness later through a spool.
An unordered compound constraint without a matching physical index therefore
declines promotion even when that spool succeeds. The exact page charge
includes covered index nodes and the independent final walk when needed.
The admission check and copy take O(T) time and O(T) copied metadata for T
tables, bounded by 128 records. A miss adds at most one bounded inspection
before ordinary work. The original complete measurement remains necessary
without a witness. Rollback may leave a checked immutable base, never a
private successor. Verify the exact budget, wrong epoch, supplied proof,
compound inversion, rejected preparation and a rollback followed by CREATE
with an unrelated index read fault armed. A dirty successor, stale cache
or failed authority predicate may never suppress that scan.

### Two-cell inline payload publication [I]

The original singleton contract below also supplies each row's admission
for a bounded unchanged-identity replacement batch. An admitted batch uses
the replacement union and the existing inline row codec. Its other tables
may carry exact replacements, with a single combined edit cap. A transaction
whose union declines retains ordinary full replacement.

A private key witness with variable extent may reach only unchanged-key
payload replacements. Require the exact predecessor, one unary
non-null BIGINT primary column and one non-null TEXT payload, unchanged
live count and RowId frontier, no segment, no deleted coordinate and no
layout change or structural edit. The private mutator proves
the old and new encoded lengths before admission. The publication visitor
still checks the reached RowId, exact ordered key, schema, version and row
source against its lent generation. Fall back through the existing checked
row route on a declined physical shape. Rebase still requires its independent
fixed-width admission. No count, typed key or trust is inferred from TEXT
content. These constant-size checks add no page transfers.
