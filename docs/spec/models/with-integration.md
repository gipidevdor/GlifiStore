# Integration witnesses for single-use common tables

Refines GFS-SQL-001 and GFS-TX-001 under the
[single-use common table](single-use-common-table.md) and
[statement-local INSERT SELECT snapshot](insert-select-snapshot.md) rules.
The native witness is `tests/relational_integration_tests.cpp` on memory
and V3 file owners with the same SQL, arguments and expected values.

| State and guard | Action | Required observation |
| --- | --- | --- |
| Parsed definition and one outer reference | Prepare the text with body, outer projection and predicate markers. Rebind twice. | Lexical marker order, labels, fresh rows and ordinary missing or excess marker diagnostics. |
| Derived operand in a join | Bind declaration columns and a reference alias, then evaluate ordered pairs. | Preserve duplicate rows and the null-extended left input. Match the explicit derived explanation, including its child SELECT and join parent. |
| Invalid source shape | Reach recursive, repeated or unused references and invalid output aliases. | Unsupported shape fails during preparation. Binding rejects duplicate or mismatched aliases and hidden names. Rejected calls publish no rows. |
| Transaction pinned before a concurrent update | Invoke a previously prepared read from the transaction and the owner. | The pinned caller keeps earlier contents and the owner sees the successor. |
| Private source and destination edits | Insert from one named source through the transaction view. Read the candidate privately and independently. | Observe private data only inside its transaction. Rollback removes the entire candidate. |
| Writing transaction, overlapping external publication | Use only the INSERT to observe the nested base table. Change that table independently before publication. | The writer conflicts and no result prefix escapes. Creating a physical table named only by the common table in another schedule permits commit. |
| Successful commit | Read the physical target after closing and reopening the file. | Same acknowledged cells and marker order. No persistent definition or extra transactional authority. |

Validate all public results by exact names, row count and typed values.
Compare plan rows to the same explicit derived tree with no marker reordering.
Charge ordinary SELECT, materialization, INSERT validation and output destruction
on rejection. The witness stores a bounded number of small SQL results, opens
one file owner at a time and uses no timing assumptions. These checks cover
the chosen interleavings only.

## Multiple definitions and binary consumers

Compose the same owner guards with the [UNION ALL evaluation](union-all-evaluation.md)
and transfer one checked result to the destination. An ordinary derived block
can consume its predecessor directly. Its qualified output hides the original
column names. A definition used by the right input remains a separate reference
from the left operand, even when its marker comes first in the statement.

| State and guard | Action | Required observation |
| --- | --- | --- |
| Two earlier definitions | Bind the second body to the first, then evaluate its sole direct consumer. | Preserve source markers, renamed columns and arm-local aliases through the derived chain. |
| Independent definitions consumed in reverse order | Bind markers in declaration order followed by the two projections. | Exact typed pairs on repeated invocation. Left and right aliases are invisible to each other. Forward capture, repeated consumption and duplicate names reject before execution. |
| INSERT with one physical source per arm | Stage the same statement with a distinct marker vector on each invocation. | A change to the right source alone conflicts on publication. |
| Failed right arm | Observe the first reached expression diagnostic and retain an unrelated private write only until conflict. | No staged row of the first arm escapes, even before rollback. |
| Fresh invocation succeeds | Close the owner and verify ordinary recovery. | The acknowledged left and right answers appear once in the target without any aborted keys. |

Use disjoint destination keys and a competing edit to the right-only table
after staging. Use a third table to keep a rejected statement's owner writable
without reading the guarded dependency in another call. Each fixture adds a
constant number of rows and synchronous operations. Charge both reached
branches and all reached destination staging on late failure. None of these
scenarios introduces a retry loop, physical mode or persistent relation.
