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

## Witnesses

Verify exact values and affected counts for hits and misses, repeated point
edits, earlier private writes, and errors without partial changes. Retained
snapshots preserve old values. Conflicting and disjoint writers follow the
ordinary revision protocol. Full column, key-changing and nonadmitted
predicate cases exercise the general executor. Native paired measurements
identify the exact published API workload and retain their verification.
