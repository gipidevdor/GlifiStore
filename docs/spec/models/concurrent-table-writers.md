# Concurrent table writers — operational model

Status: **[I] implemented with bounded local verification**, specified and reviewed before code on 2026-11-29. Scope:
`GFS-TX-TABLE-001`, `GFS-TX-001`, `GFS-HAZ-001` and `GFS-HAZ-005`.

## Owners, initial state and modes

One `DatabaseState` owns immutable catalog publication, the commit mutex and the
optional snapshot file/WAL. Each thread-confined transaction owns its pinned
catalog `S`, optional private candidate `W`, and bounded sets of table names `R`
(observed) and `X` (written). Initialization is active with `S` retained, `W`
absent and both sets empty. Memory and file modes use the same ordinary
validation rule. File-backed exact-hit sparse updates can refine this rule
under the additional [row-version guards](v3-row-version-validation.md).
File acknowledgement continues to follow the admitted persistence boundary.

Each published resident table has an in-memory revision `v`, initialized to zero on open.
Every commit that writes that table sets `v` to the new catalog generation. The
revision is transient concurrency metadata; it is not added to catalog encoding
and is meaningful only within one live authority. Tables cannot be dropped in
the current SQL subset. Creation is validated against absence in `S`.

The durable catalog separately encodes physical revision and, when they
differ, logical revision. Checked pure consolidation preserves the latter.
The [logical revisions](v3-logical-table-revisions.md) model refines
observed-only dependencies and exact-hit placement rebase.

## States and guarded transitions

| Event | Guard and action | Outcome / successor |
| --- | --- | --- |
| Parse statement | Active, healthy authority | Existing parser outcomes; no database observation for syntax failure |
| Observe table | Parsed SELECT or supported DML/DDL identifies table `t` | Add `t` to `R` before database-dependent evaluation, including failing statements; preserve previous `W` on statement failure |
| Successful write | Candidate evaluation and catalog validation succeed | Install candidate and add `t` to `X`; all required set allocation occurs before installing a candidate |
| Read-only commit | `W` absent | Existing successful snapshot completion; no new generation and no table revalidation |
| Prepare write commit | Commit mutex held, healthy authority | For every name in `R ∪ X`, require matching existence and matching revision in `S` and current `C` |
| Validation conflict | Any observed table was created or its revision changed | Return `conflict`, terminate transaction and release private/snapshot/database owners |
| Merge | Validation succeeded | Build private `N` from current `C`, replace only tables in `X` with `W` tables; assign next catalog generation and table revisions |
| Unchanged-generation fast path | `C.generation == S.generation` | Reuse the owned private candidate with a bounded RAII metadata guard; restore attempted generation/revisions on every unsuccessful path; disarm only before infallible publication |
| Admission/encoding/preparation failure | Before persistence | Return checked failure or existing allocation exception; retain active transaction and original private candidate, publish nothing |
| Persist and publish | Fully validated `N`, publication node prepared | Use the existing serialized file commit; publish `N` once on success, terminate transaction |
| Indeterminate persistence | Existing storage contract reports indeterminate | Poison authority, terminate transaction, publish no unacknowledged candidate; reconciliation follows existing contract |
| Rollback/destruction | Existing thread-confined lifetime preconditions | Discard private candidate and table sets; retain no new committed state |

Explicit consolidation observes and writes the [eligible tables in its captured
catalog](catalog-wide-consolidation.md). A no-op creates no write generation.
Later creation and changes outside that selected set survive the disjoint merge.

## Overlay composition

For catalogs `C` and `W`, let `overlay(C, X, W)[n]` be `W[n]` for names
in the admitted write set `X` and `C[n]` otherwise. The empty set acts as the
identity on table contents. If `X ∩ Y` is empty, the two overlays commute on
table contents provided the respective dependency checks and global limits
admit both publication orders. Each table then comes from exactly one writer
or from the original catalog. The law does not commute catalog generations,
revision numbers, persistence acknowledgements or conflict outcomes. Even
when sets of writes are disjoint, an observed dependency or an intermediate
limit can reject an order. The commit mutex remains the authority for those
observations. The [extent edit](catalog-size-reuse.md#extent-edits-and-disjoint-rebase)
is the projection of an admitted memory point overlay onto encoded byte count.

### SELECT with several source tables

After parsing succeeds, an active transaction visits each SELECT's FROM
operands from left to right, descending into each derived SELECT at its source
position. It then visits the expression SELECTs of the enclosing block in
parser encounter order, including children of ON and unselected CASE arms.
Each use records the underlying table name, including alias and self-join
uses. Binding and evaluation begin only after observation succeeds. All
scopes borrow the same visible catalog, including any earlier private writes.

An empty result, skipped branch or missing table still constitutes an
observation of each named source. Exhausting the existing 256-name limit or
failing to allocate an observation keeps the transaction active with the
admitted prefix of observations and its previous working catalog. A query
through the read-only database API needs only the lifetime of the captured
snapshot. A writing transaction subsequently validates every observed name at
its ordinary commit boundary. Read-only completion retains its existing rule.

For S source occurrences, D distinct observed names and maximum name length B,
lookup and insertion take O(S B log(D+1)) worst-case time. Resolve the
insertion position during that lookup and insert at the known position only
after admitting a new name. The table set owns
at most 256 names. Observation uses stack proportional to the sum of FROM-tree
depths on the bounded chain of nested SELECTs and performs no I/O. Required
witnesses include changes to a joined table, a
nested table, a failed read of an absent source, and earlier private writes visible
to a nested read. See [ADR 0041](../../adr/0041-relational-read-dependencies.md).

## Invariants and resource bounds

1. Published tables/catalogs are immutable, and one commit authority still orders
   validation, persistence and publication. SQL preparation by distinct
   transactions may overlap; simultaneous WAL/main-file writers are not added.
2. A successful merge cannot overwrite a table outside `X`; later reads inside
   a transaction continue using its original snapshot plus its own candidate.
3. Every successful or failed database-dependent observation is validated when a
   writing transaction commits. Read/write dependency cycles across tables must
   cause at least one conflict. Revision comparison catches change-and-revert.
4. Two ordinary writers of the same table conflict even when touching different
   rows. The exact-hit row-version refinement has its own narrower dependency
   and rebase proof. General record and predicate validation remains open.
5. Candidate validation includes the merged catalog's global size/table/cell
   bounds before persistence. Individually admissible writers may jointly exceed
   a limit; the later commit must reject without losing the earlier commit.
6. The metadata restoration guard retains its own candidate owner, including
   after a poisoned transaction releases ownership. Its bounded restoration
   records are allocated before metadata mutation; restoration does not allocate.
   No publication preparation or other allocation occurs after successful file
   persistence. Guarded reuse avoids an additional catalog copy for an unchanged
   starting generation; merging stale disjoint writers still copies current data.
7. Table sets are bounded by parsed observations and the existing SQL identifier
   bounds. Admit at most 256 distinct names per transaction; overflow returns
   `limit` before candidate installation. No unbounded retry or hidden SQL replay.
8. Reopen starts a new authority with no surviving old snapshots; transient zero
   revisions are sufficient initially because later changed tables receive a
   strictly increasing catalog generation. Generation exhaustion is checked.

## Review and refinement obligations

Before code, review statement classification, failed-observation tracking,
consolidation, revision initialization and global merge admission. Native tests
must cover same-snapshot disjoint writers in memory and file modes; same-table
conflicts; read/write cycles; failed reads of absent tables; creation races;
change-and-revert; stale readers; statement failure; terminal lifetime; reopen;
and bounded multithreaded contention. Persistence fault coverage remains with
the snapshot/WAL campaign and must be rerun after integration. An isolated
fault-engine test additionally interrupts each observed commit I/O boundary
after one disjoint writer has already committed. On reopen, both the old and
new admissible states must retain that first acknowledged writer; the second
writer is either wholly absent or wholly present, with indeterminate/poison
outcomes preserved. Use bounded small fixtures and remove each disposable case.

Each fault test invocation must acquire an exclusive scratch root before it
creates case directories. Use the configured test parent, or the native
temporary directory when no parent is configured. A failed root acquisition
ends the test without adopting an existing directory. Successful acquisition
owns all descendant fixtures until process-scope cleanup. This keeps the writer
fault and consolidation schedules independent when CTest starts them together.

Map implementation `R/X` sets, table revision and merge candidate to this model.
Review initialization, invariant preservation and refinement separately. Tests
and a review of this descriptive model are not a formal correctness proof or a
physical durability qualification. No throughput advantage over another engine follows
without a matched benchmark.

Pre-implementation design review: the coordinator and implementation worker
reviewed initialization, failed observations, change-and-revert, cross-table
read/write cycles, merged admission, no-op consolidation and the publication
boundary before implementation. A rejected `query` containing a write statement
has no database observation to track. This review is not qualified independent
verification.
