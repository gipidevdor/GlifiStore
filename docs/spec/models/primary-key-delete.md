# Copy-on-write DELETE by primary key

- Requirements GFS-TX-001, GFS-TX-TABLE-001, GFS-STORAGE-001 and GFS-PERF-RSS-001
- Authorities [generic key validation](dml-primary-key-validation.md), [delta directory](delta-row-directory.md), [point transaction model](memory-point-update-transactions.md) and [ADR 0039](../../adr/0039-primary-key-delete.md)

The states are `Observed`, `Probed`, `Preparing`, `Staged`, `Published`
and `Rejected`. The fast path admits equality on a checked unique key with
a same-type or NULL literal or bound parameter on a delta-only table. It
uses the existing point predicate guard, including the bound on TEXT work.
Consolidated tables, missing witnesses, unsupported predicates and a full
deletion directory retain the ordinary executor. An ordinary file catalog
and a memory catalog use the same staged operation and snapshot ownership.

| State and guard | Transition and outcome |
| --- | --- |
| `Observed`, admissible predicate and exact catalog extent | Validate supplied values and bind the predicate. Probe the current owner. Charge three logical visits per row and enforce the final parameter count before preparing a candidate. |
| `Probed`, miss | Record a write with zero affected rows. Retain the logical rows, schema, extent and witnesses. Conflicts follow ordinary table revisions. |
| `Probed`, hit | Determine the canonical encoded extent of the removed row. Prepare a new key witness and the write-set entry. Prepare a private deletion directory and detach the hit block if the row owns TEXT. |
| `Preparing`, admission or allocation failure | An unadmitted shape uses the ordinary route. An allocation failure rejects the statement and retains the prior private rows, extent and lookup. No partial deletion is installed. |
| `Preparing`, complete | Mask one physical ordinal. Release its cells in a private block if the row owns TEXT. Publish the new visible row count and key witness to the transaction-private catalog together. Invalidate fixed file offsets for the affected table. |
| `Staged`, commit | Check table revisions, validate required merged bounds and publish through the existing transaction authority. File commits encode the compact logical sequence in the existing format and use the same WAL. |

When every staged statement is an ordinary file DELETE miss and commit still
owns the original snapshot, the only persisted change is the generation at
its checked fixed offset. The existing patch path verifies the previous
bytes and publishes through the same WAL. Keep the exact catalog extent,
fixed-offset witnesses and in-memory revision semantics. Test exact
payload bytes and both same-table and disjoint commits. A memory rebase of
point updates and deletes can reuse its net byte change since these writes
preserve schema and cannot increase the row or cell counts.

## Predicate preparation

The planner borrows the current table and parameters through one synchronous
call. A recognized predicate accepts the primary column on either side of
equality. The ordinary binder checks column scope and parameter availability
after every supplied value passes admission. Fixed work applies to same-type
comparisons, including TEXT when either side is bounded below 64 bytes. NULL
produces an exact miss. The indexed lookup uses the same key ordering as the
ordinary comparison. A checked probe charges three expression visits for each
logical row, including a miss, before checking for unused parameters. Longer
TEXT comparisons and other shapes follow the ordered scalar scan.

A plan contains an optional logical ordinal and the canonical encoded bytes of
that row's cells. An exact miss returns no ordinal and zero removed bytes. The
row count occupies a fixed-width field, so the byte extent decreases by the
removed cell payload including cell tags. The byte count visits the hit row
once and obtains TEXT lengths without copying payloads. The plan holds no
borrow and can be installed only against the table version used to prepare it.

## Logical order over fixed blocks

Let the physical row positions of deleted rows be `p[i]` in ascending order.
Store the ordered boundaries `p[i] - i`. For live ordinal `r`, count the
boundaries at most `r` and add that count to obtain the physical ordinal.
Equal boundaries represent adjacent deleted rows. Inserting a deletion at
live ordinal `r` inserts `r` after equivalent boundaries and decreases
every later boundary by one. This preserves survivor order and leaves
every physical position in untouched blocks stable. Index width and the
fixed gap bound are checked before staging. A compact ordinary replacement
clears the map. Appends address the physical tail and preserve gaps.

The directory may hold at most one block's worth of gaps, up to 64 rows.
This bounds retained dead cells for wide schemas as well as narrow ones.
Store the first boundary inline.
Larger maps are prepared privately and shared as an immutable owner. For a
row without a TEXT value, editing the directory alone can mask the row. Its
unused fixed-width cells own no dynamic storage, and all blocks may stay
shared. If a TEXT value is present, detach at most one block with its group
and section, and omit the deleted cells from the copy. Older snapshots retain
the original blocks and translation. Empty results release their whole row owner.

No-gap lookups use the direct block path. A single gap uses one comparison.
General lookup uses at most `O(log(G + 1))` comparisons with `G <= 64`.
Gap preparation takes `O(G)` work and retained ordinals. A block detach
takes `O(B C + T)` work for `B` rows, `C` cells per row and `T` copied text
bytes, plus the existing section-reference bound. Appending and regular
updates resolve writable logical rows through the same map. File encoding
and reopen use the current logical row count and wire order. The format
stores no gap or lookup metadata.

## Key lookup after deletion

The planner borrows the validated table and its current lookup before any
edit. The deletion ordinal must name a live row in this table. An invalid
owner or ordinal is rejected before locating or allocating a replacement.
All ordinals in the indirect lookup are already a complete permutation of
the current logical rows. Only the transaction may pair the returned lookup
with its successor row directory, and it installs both after all fallible
preparation.

- A physically ordered sequence remains strictly ordered. Only the surviving
  endpoints participate in determining whether a BIGINT sequence is dense.
  An empty result has no endpoint or density witness. A singleton is ordered.
- For an indirect lookup with at least two survivors, locate the removed
  key's rank by binary search over the borrowed permutation. Its entry must
  equal the deletion ordinal before the planner creates a destination.
  Transfer the two disjoint runs on either side of that rank into a separate
  destination, mapping every old ordinal `x` to `x - (x > deleted)`. The
  deleted ordinal is the only one omitted. The map is a strictly increasing
  bijection between surviving old positions and new logical positions, so
  the order continues to describe exactly the surviving keys.
- Narrowing is checked at the owner boundary through the row cap, which fits
  the unsigned ordinal type. Decrement applies only to values greater than
  the removed ordinal and cannot underflow. The old lookup and new storage
  do not overlap. Transfer does not read or write any partial tail beyond
  its run. Allocation failure rejects preparation with `limit`.

With `R` old rows, `G` gaps and keys of at most `K` bytes, the ordered path
uses two logical row lookups at most, with `O(log(G + 1))` translation work
and constant auxiliary and retained space. An indirect preparation performs
`O(log R)` key comparisons, each requiring a row lookup and at most
`O(K + 1)` key work. It then uses `O(R)` ordinal transfers, temporary and
retained space for one `R - 1` ordinal vector, and no file I/O. Older
snapshots retain the original lookup and its row directory. A vector
implementation must match every result of the scalar map at unsigned
boundaries, for empty and short runs, and across vector tails. An accelerated
default requires paired native measurements for its admitted shape.

Verify first, middle and last deletion, adjacent gaps, repeated deletes,
misses, the cap and fallback, append after deletion, unordered keys, a
pinned old reader, rollback, checked diagnostics, exact reopen bytes and
revisions. Test older bytes through the current decoder. Measure staging,
commit and process memory separately under matched workloads.
