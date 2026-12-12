# Memory point updates and transaction publication [I]

- Requirement GFS-TX-001 and GFS-STORAGE-001
- Authorities [transaction model](engine-concurrency.md), [transaction append](transaction-append.md)

## Authority and guards

`Q = {Observed, Prepared, Staged, Validating, Published, Rejected, Terminal}`.
The existing immutable catalog owner remains the snapshot authority. The
writer mutex serializes revision checks, preparation and publication. A
publication contains the exact logical catalog encoding extent of a memory
database, including its fixed header. Ordinary checked validation establishes
the initial extent and reestablishes it after a general mutation. Extent
metadata has no wire representation.

A memory point plan admits only a matching primary-key predicate on a
validated logical owner. The [lookup witness](memory-primary-key-lookup.md)
binds the table version and position. The SQL planner checks the bound
mutation and prepares owning non-key replacement values before any table
access that can change private state. A staged statement updates an existing
row in one private copy-on-write block. Every right-hand side observes the
same original row. A checked miss stages zero affected rows and preserves
the existing written-table and conflict semantics.

| Transition | Guard and effect |
| --- | --- |
| Observed to Prepared | Check the available lookup and the current exact extent. Resolve the matching ordinal or a checked miss. Require a supported assignment and matching key semantics. Ordinary statements use the existing executor and checked catalog validation. |
| Prepared to Staged | Subtract the canonical replaced bytes from the known extent and admit the complete replacement within the snapshot limit. Prepare the writable block and write-set entry before transferring replacements. Preserve row count, key, schema, owner order and lookup witness. Keep the new exact extent privately. |
| Staged to Validating | Acquire the existing commit mutex. If the published owner is identical to the retained immutable transaction snapshot, all observations match. Otherwise validate every observed table against the published catalog. A newer disjoint generation allows rebasing the private written tables on the current catalog. |
| Validating to Published | Reuse the private exact extent on its original generation. For transcripts consisting solely of memory point statements, add the signed extent change to the checked current extent. No row, cell, table or key-count bound changes under those statements. Other rebases use full validation. Prepare publication, then install the candidate with its new generation and extent. |
| Any rejected step | Keep the prior published catalog and its extent. A failed statement leaves earlier private work intact. An extent failure before commit publication leaves the private transaction retryable. An observed-table conflict keeps the ordinary terminal result. |

The [keyed DELETE refinement](primary-key-delete.md) can also use the net
extent change because it only removes rows and preserves the table schema.
Point-only status belongs to one transaction and is cleared by an ordinary
statement that writes catalog state, an admitted append, or explicit
consolidation. The net byte change is safe across disjoint rebases because
all changed tables retain the exact observed revisions. The current catalog
already satisfies global limits, and only the approved byte charge can change
under the rebased statements. Rebase checks growth and contraction without
signed overflow. The committed memory catalog carries the resulting extent
as part of the same immutable publication.

During preparation, the revision restoration guard borrows from the local
candidate owner. That owner is declared first and outlives the guard even
when the transaction releases its own references after an indeterminate
result. The guard restores the touched revisions and generation on failure.

## Shared working-catalog installation

The transaction exclusively owns its working state and written-table set.
After binding and admission, write strategies share the transition from
a prepared candidate to an installed working catalog. A prepared candidate
either owns a validated detached catalog or carries an admitted edit on a
private catalog. The generic executor performs the complete edit and
validation on a detached catalog during preparation. The append, fixed
update, logical update and keyed DELETE strategies can reuse the previous
working owner and delay their edits until installation.

| Transition | Guard and effect |
| --- | --- |
| Prepared to Registered | Before editing the private catalog, insert its table name into the written-table set. Record whether this insertion is new. An allocation failure leaves the written-table set and prior working owner intact. |
| Registered to Installed | Run the chosen private edit, or use the already validated detached catalog. A successful edit installs the prepared owner and its checked metadata by a nonthrowing move. A checked miss is a successful edit with no row changes. |
| Registered to Declined | A conditional edit can decline before changing any private rows or metadata. Erase only a new registration and preserve the prior working state. Execute the general path when the statement permits fallback. |
| Registered to Failed | Every throwing operation of a private edit precedes the installation of its row changes. Erase only a new registration and propagate the failure through the strategy's existing diagnostic boundary. Preserve earlier accepted statements. |

Any delayed edit must guarantee that a decline or exception leaves the
private catalog's logical state intact. This is a strategy precondition.
One scoped guard owns the provisional registration. Each strategy installs
its candidate directly and disarms the guard only after the nonthrowing
move, keeping the edit and installation in the same routine. The guard
restores the written-table set on scope exit and does not roll back row
edits. Successful edits settle all allocating work before changing rows or
checked witnesses. Read dependencies and durable publication are outside
the transition. The caller retains the candidate and borrows bound inputs
only for the synchronous edit.

For `W` previously registered writes and a table name of `L` bytes, the
common part performs one ordered-set insertion with at most
`O(L log(1 + W))` comparison work. A failed edit erases by iterator only
when the insertion added a new entry. Scratch is constant, and a new
registration retains one node and the owned table name. The existing
prepare and edit bounds apply separately. No additional pass, dispatch
allocation, worker or file I/O is needed.

## Copy-on-write for owning replacements

After every right-hand side passes admission, an edit of a shared boxed
block can omit the assigned cells from the detached copy. Inspect only the
bound targets to select this route when an old TEXT value is at least one
string object wide. A bounded column mask names the complete replacement
set for the selected row. Prepare the replacement block by copying the
unchanged cells and leaving those destinations initialized to NULL. End
the old-value borrows before installing the copied ownership path, then
move the staged replacements into the destinations without allocation or
another checked outcome. The intermediate NULLs are private to the
serialized edit and cannot be observed. A failure during preparation
preserves the original block and the staged replacements. A private block
is edited directly. Packed integer blocks keep the existing detach path.

This changes the cost of detaching a boxed block with B cells, A assignments
and U bytes of unchanged owning payload to O(B + A + U) time and O(B + U)
new retained storage, with one column bit per admitted schema ordinal as
scratch. The ordinary copy also reads and allocates the overwritten TEXT
payload before releasing it. Both routes use one participant and the same
durable bytes. Evaluate and admit assignments in source order before either
route. Test multiple unsorted target columns, retained cells in the same
block, repeated writes, exceptions before installation and pinned readers.

## Witnesses

Verify exact values and affected counts for hits and misses, repeated point
edits, earlier private writes, and errors without partial changes. Retained
snapshots preserve old values. Conflicting and disjoint writers follow the
ordinary revision protocol. Full column, key-changing and nonadmitted
predicate cases exercise the general executor. Native paired measurements
identify the exact published API workload and retain their verification.

Sweep allocation failures across a staged append to a previously unwritten
table. An independent writer that observed the table must still commit after
the rejected append and the admission of earlier writes on another table.
The same schedule with a successful append must conflict. This distinguishes
private row rollback from rollback of its new written-table registration.
