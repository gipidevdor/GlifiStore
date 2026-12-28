# INSERT SELECT integration obligations

Refines GFS-SQL-001 and GFS-TX-001 under the
[materialized evaluation](insert-select-evaluation.md) contract.
Scope is a synchronous SQL statement on an ordinary memory or V3 file owner.
The [private append](transaction-append.md) and
[V3 publication](v3-sql-catalog-publication.md) contracts govern the destination.
Use the public API in `tests/relational_integration_tests.cpp`. Compare exact
typed rows after each relevant transition and again after independent reopen.

| State and guard | Action | Observable obligation |
| --- | --- | --- |
| Prepared or direct mutation | Admit a fresh positional binding on each invocation. | A read-only entry rejects the statement. A successful write returns only its affected count. |
| Source reached | Use the transaction view, including earlier private changes. Complete the ordinary SELECT once before appending. | A self-copy sees the pre-statement destination. An empty projection supplies its bound width and no rows. |
| SELECT rejected | Propagate the original failure before destination row checks. | No staged row survives, including when a later destination duplicate was inevitable. |
| Source completed | Apply the same column mapping, omission, coercion and key constraints as VALUES in encounter order. | Distinguish invalid binding or width from nullability and uniqueness violations. Check duplicates within the batch and against existing keys. |
| Explicit owner, rejected statement | Discard the failed candidate and keep earlier accepted writes. | Subsequent private reads and writes work. Rollback removes the entire private set. |
| Explicit owner, staged copy | Keep every observed source and the destination in validation, including a join peer. | Independently replace each dependency before commit. Require conflict, closed transaction and zero leaked rows. A disjoint publication permits commit. |
| Successful commit | Publish the complete result and all earlier private edits together. | A separate reader sees the acknowledged result. A fresh ordinary file open returns those exact rows. |

Use one exclusive handle per file with overlapping transactions on that
handle. Isolate conflict cases from additional reads by the candidate writer.
A later diagnostic must never mask the first reached failure. Check SQL row
order with explicit ordering, and compare the final committed contents after
the cancelled and conflicting calls.

Charge ordinary SELECT preparation, evaluation and output ownership for S
source rows and B output bytes. A reached destination adds ordinary insertion
and constraint work on T existing and up to S incoming rows. A late rejection
can pay both full costs and destruction. The small test oracle retains O(B)
expected output and reads the committed rows again on reopen. These witnesses
do not establish device durability, large-input bounds or scheduler fairness.
