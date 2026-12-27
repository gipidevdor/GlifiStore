# V3 bounded primary erasure rebase [I]

Requirements `GFS-TX-001`, `GFS-TX-TABLE-001`, `GFS-FINAL-PAGED-HTAP-001`.
Authority [ADR 0102](../../adr/0102-v3-bounded-erasure-rebase.md).
Composition: [bounded predicate validation](v3-bounded-predicate-validation.md),
[sparse writes](v3-sparse-transaction-write-set.md), [group commit](v3-bounded-group-commit.md).

Extend the bounded unchanged-key primary UPDATE history to include successful
row-backed fixed-width nonnullable BIGINT DELETEs admitted by the same unary
primary equality or normalized range planner. Only the original stable row
identities may be retained or erased. INSERT, key replacement, consolidation,
SELECT, unsupported shape or failed database-dependent observations close the
finer mode as before. Each admitted table has a nonempty net edit set at commit.
Tables with segment placement may still qualify under the previous
replacement-only proof; erasure refinement requires both checked owners to
have zero consolidated rows and no segment manifest. A metadata-only
placement can retain the complete row-backed physical graph while advancing
the consolidated prefix. It closes the erasure refinement just like physical
segment placement because the bounded mixed writer cannot shorten that prefix.
A group containing erasure is admitted only on one table,
where the existing bounded mixed structural writer can stage the complete union.

## State and invariants

An active transaction retains its original registered immutable epoch and
checked catalog extent. For an original live key, the sparse edit contains
its original RowId and an optional successor row with the same RowId. A null
successor represents an erased original. The edit never changes its original
identity. For an originally absent key, an absence witness names that key
under the same original owner. A miss in the private view of a previously
erased row is already covered by its original-hit witness; it must not be
recorded as original absence. Repeated DELETE or UPDATE of that missing
private row preserves its zero affected count. Each successful normalized
interval covers its original matches and all reached holes. A predicate whose
probe is skipped because the private source is empty or the domain is not
admitted retains the conservative route.

Let N be the original base live row count and D the number of already erased
original identities before a successful statement. Its private input count is
N-D. A successful UPDATE retains the existing maximum admissible private
row count W determined by actual work and assignment evaluation. The base
count must be at most min(kMaxRows, W+D). The bound is intersected with those
from earlier statements. The admitted DELETE performs only the existing
constant predicate charge of three or seven visits per live row; the maximum
admitted count always fits that charge. Its base count limit is kMaxRows.
The current base count, less the same earlier own erasures, therefore fits
each original successful statement's work on serial-equivalent inputs. Neither
an encounter rank nor unproved arithmetic is used to infer acceptance.

| State/event | Guard and action | Outcome |
| --- | --- | --- |
| Active, preparing DELETE or UPDATE | Bind/evaluate through ordinary admitted bounded sparse planner. Retain the original key, original hit/absence and translated base cardinality bound. Prepare all fallible metadata before acceptance. | Complete private successor, or original checked outcome and closed finer admission. |
| Prepare commit | Verify original and current registered owners, actual schema, layout, fixed-width extents and retained bounds. Require each current replacement to preserve its original RowId; count every erasure against original and current live extents. Verify every original hit and latest hit, comparing exact identity, version (across data changes), full typed values, plus every original absence and latest absence. | Independent updates/erasures may proceed; a changed identity, version, values, filled hole, invalid geometry or incompatible layout declines or returns the reached checked error. |
| Rebase | Copy each exact net edit to a private view of the current immutable descriptor. Reset incompatible rank witnesses. Decrement the exact current row/cell/byte extent once per erasure with checked arithmetic; retain current high water. | One private successor preserving other rows, exact catalog quota and all older snapshots. |
| Group with structural edits | Require all original bounded predicates disjoint by table/key and all changed tables equal to one row-backed table for the entire group. Validate each member before constructing the same bounded mixed structural union; subtract each erased RowId exactly once. | One private successor through the existing single-table path-copy writer, or ordinary per-member fallback. Replacement-only groups retain their earlier multi-table route. |
| Arm/publication or checked failure | Existing exclusive writer, catalog root and WAL authority. No new wire record, key order or failure class. | Ordinary success, definite before-arm rejection/terminal conflict or indeterminate outcome with reopen. |

A hit deleted and replaced by another transaction at the same key conflicts,
even if its payload matches. A hole filled by another transaction changes the
predicate set and conflicts. A row deleted within the same private history
can still contribute an original hit to validation. A DELETE without a reached
edit and no other net edit retains ordinary metadata-only publication and
revision semantics. The prior incompatible metadata-only revision guard
continues to apply. Current membership unrelated to selected predicates may
change; identity and version checks preserve serial-equivalent logical
outputs of successful admitted statements. No new read dependency is admitted.

## Bounds and assurance obligations

For K <= 64 admitted distinct observed keys across T <= K tables and fixed
width C <= 32, the retained edit and absence metadata costs O(K C + T). Key
probes read O(K H) bounded paths, for checked catalog/index/directory height
H at fixed page size, plus O(K C) cell comparisons. Translated cardinality and
extent checks use checked O(K+T) arithmetic. The group overlap test remains
O(K log(K+1)). Constructing a one-table union uses the existing bounded mixed
structural writer, which copies touched paths, may allocate fresh pages and
retain existing graph links, and declines to its ordinary reconstruction path
under incompatible physical admission. No change to existing worst-case
fallback O(N C) rows/cells and checked page I/O. A changed multi-table
transaction may use the existing ordinary replacement when its structural
shape cannot share a path-copy plan; the group itself declines that shape.

Native witnesses: sequential disjoint and overlapping stale erasures, a stale
erasure rejected across a checked metadata-only descriptor transition (an
accepted V3 placement state, exercised with a native fixture), holes
filled, change/revert and delete/reinsert, private deleted-key observations,
zero-live successors, mixed replacement/erasure histories, cap boundaries,
row-version and extent checks, old snapshots, physical identity and exact
reopen. Exercise groups with actual concurrent callers, overlap/phantom
fallback, the existing before-arm and armed I/O cuts, and the optional deferred
checkpoint mode. SQL and physical first failures and resulting state are
separate proof obligations. General INSERT identity rebase, SELECT/predicate
reads, arbitrary grouped structural changes and persistent page retirement
remain open.

Implementation: [private transaction overlay and group rebase](../../../src/core/paged_transaction.cpp),
[transaction dispatch](../../../src/core/database.cpp). Native witnesses:
[public erasure histories](../../../tests/v3_public_database_tests.cpp) and
[structural publication schedules](../../../tests/concurrent_writer_fault_tests.cpp).

The [native mixed structural campaign](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/erasure-results.md) records 96 exact observations, with zero conflicts in all 48 candidate observations. The eight-writer 100k grouped COW steady and stale throughput ratios against the predecessor are 3.300 and 2.023. The final native checked metadata-only descriptor witness independently confirms terminal conflict, exact row visibility and unchanged latest publication on an incompatible stale erasure.
