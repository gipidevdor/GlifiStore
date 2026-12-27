# V3 bounded primary predicate validation [I]

Requirements `GFS-TX-001`, `GFS-TX-TABLE-001` and `GFS-FINAL-PAGED-HTAP-001`.
Authority [ADR 0099](../../adr/0099-v3-bounded-predicate-validation.md).
Composition: [row versions](v3-row-version-validation.md), [sparse writes](v3-sparse-transaction-write-set.md),
[logical revisions](v3-logical-table-revisions.md), [bounded group commit](v3-bounded-group-commit.md).

The existing successful sparse UPDATE refinement admits an unchanged-key,
fixed-width nonnullable BIGINT table. Its predicate may now be a unary primary
key equality or a normalized interval with at most 64 candidate signed keys,
using the existing binding, expression and range preparation contract. Only
successful histories of these UPDATEs can retain finer validation. Each
successful probe contributes either its original stable row identity and
version (through the existing edit), or the absence of that exact key in the
checked private source. With exclusively unchanged-key replacements, a
private absence is an original absence. An interval's enumerated keys cover
all representable matches, including holes. Null or unprobed empty shapes,
failures, ordinary staging and other database observations keep table validation.

## States, transitions and invariants

An active transaction owns its original checked epoch, table descriptors and
private edits. The finer mode starts open; a database-dependent attempt closes
it until the successful sparse UPDATE proves the required coverage. The mode
can only remain open or close within that transaction. A successful statement
owns its complete replacements, absent keys and actual remaining work before
settlement. It keeps the minimum admissible row-count ceiling over its history,
computed with the ordinary three visits per equality row or seven per range row.
No accepted statement is re-evaluated. Every retained absent key is disjoint
from the net replacements. At most 64 distinct keys (hits plus absences) per
publication across all observed written tables may take the finer route.
A table with solely absent keys continues to use ordinary publication unless
it also has a net replacement in that transaction. The existing metadata-only
logical revision guard remains in effect.

| State/event | Guard and action | Outcome |
| --- | --- | --- |
| Active, preparing a statement | Existing binding and bounded probes establish exact hits or absences. Stage absent keys before accepting any new edits. A speculative decline or failed logical check retains the original statement error/order and closes finer admission. | Complete private successor or previous private state. |
| Commit against unchanged descriptors | Use ordinary plan. | Existing success/rejection/rollback outcomes. |
| Commit against changed descriptors | Check owner, schema, extent, work ceiling, placement, all observations and key cap as previously. Check old and latest exact rows for identity/version/values. Check each recorded absence under both checked owners using the authoritative primary lookup. | Changed hit or newly present key conflicts. Old witness inconsistency is corruption. Reached I/O failure before arm retains active transaction. |
| Successful validation | Rebase unchanged-key replacements onto the current directory and exact current count. No identity/rank borrowed across an incompatible directory. | Private successor, preserving unrelated changes. |
| Bounded group | Enforce the cap on all distinct per-member predicate keys and reject any inter-member overlap conservatively. All members require a net replacement on every admitted table. Validate each source before staging the disjoint union. | One existing atomic publication, or ordinary per-member fallback. |
| Failed guard or changed key | Existing table conflict semantics or group decline. | Terminal conflict for individual stale publication. |

A key inserted into a hole changes the interval result and causes a conflict.
The absence lookup names the original or latest checked immutable catalog
owner. The preceding shape check binds its actual table and schema descriptor
and checked cardinality. Index absence carries no row witness, and its
descriptor identity derives from that catalog owner and checked key path.
An insert and delete leaving the same absent endpoint can serialize before this
transaction because it has no earlier observation of that intermediate row.
A hit changed and restored still conflicts through its version. Outside the
predicate set, unrelated insertion/deletion or value changes do not affect
its truth or assignments. Assignment order remains the existing encounter
order; full successful work admits every prefix after an unrelated count/rank
change. Pure layout changes retain the existing logical-revision rule. No
new persistent state, retry, second authority or durability relaxation is
introduced.

## Resource and refinement obligations

For K <= 64 distinct admitted keys, T <= K tables and fixed-width C <= 32,
accumulate bounded ordered absence metadata per table. Each range probes at
most 64 keys and a statement retains at most 64 new absence entries. Sorting
and merging the bounded absence metadata uses O(K log(K+1)) comparisons and
O(K) ownership. Validation reads at most two bounded indexed paths per key
under the actual owners and compares O(K C) hit cells. Including checked
catalog/extent acquisition, costs are those of the previous row-version
model plus the bounded absence paths. No full additional row traversal is
required for the refinement. A declined proof retains ordinary validation and
ordinary preparation/reconstruction, with bounded extra candidate work.
Group overlap checking is O(K log(K+1)) using the fixed-capacity array of
qualified table/key pairs. Temporary and retained absence memory is bounded
by the same per-table cap; the existing catalog table limit bounds the
number of private tables. All allocation occurs before durable arm.

Verify disjoint range and point updates, holes filled before commit, misses
followed by hits, absence endpoints, changed/restored existing rows, group
admission and phantom fallback, repeated prefixes, more than 64 combined
keys, work-bound change, pinned snapshots and recovered values. The previous
failure and fault schedules remain applicable to the unchanged writer plan.
The [bounded erasure refinement](v3-bounded-erasure-rebase.md) extends this
proof to admitted row-backed DELETE histories and mixed one-table groups.
Unbounded predicates, SELECT dependencies and other structural edits
remain under table validation.

Implementation: [private transaction overlay and validation](../../../src/core/paged_transaction.cpp),
[range work accounting](../../../src/execution/executor.cpp). Native witnesses:
[public transaction outcomes](../../../tests/v3_public_database_tests.cpp) and
[group and bounded workload cases](../../../tests/concurrent_writer_fault_tests.cpp).
