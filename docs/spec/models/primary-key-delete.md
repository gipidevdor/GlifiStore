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
| `Observed`, admissible predicate and exact catalog extent | Validate supplied values and bind the predicate. Probe the current owner. Charge the reference logical visits per row and enforce the final parameter count before preparing a candidate. |
| `Probed`, miss | Record a write with zero affected rows. Retain the logical rows, schema, extent and witnesses. Conflicts follow ordinary table revisions. |
| `Probed`, hit | Determine the canonical encoded extent of the removed row. Prepare a new key witness and the write-set entry. Prepare a private deletion directory and detach the hit block if the row owns TEXT. |
| `Preparing`, admission or allocation failure | An unadmitted shape uses the ordinary route. An allocation failure returns `limit` with optional text and retains the prior private rows, extent and lookup. No partial deletion is installed. |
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
call. A recognized unary predicate accepts the primary column on either side
of equality. Complete composite points follow the
[key conjunction model](key-comparison-conjunction.md). The checked predicate
must preserve column scope and parameter availability after every supplied
value passes admission. Fixed work applies to same-type comparisons,
including TEXT when either side is bounded below 64 bytes. NULL produces an
exact miss. The indexed lookup uses the same key ordering as the ordinary
comparison. A checked probe charges the original expression visits for each
logical row, including a miss, before checking for unused parameters. Longer
TEXT comparisons and other shapes follow the ordered scalar scan.

A plan contains an optional logical ordinal, its hit rank when the lookup
is composite, and the canonical encoded bytes of that row's cells. An exact
miss returns no ordinal and zero removed bytes. The row count occupies a
fixed-width field, so the byte extent decreases by the removed cell payload
including cell tags. The byte count visits the hit row once and obtains TEXT
lengths without copying payloads. The plan holds no borrow and can be
installed only against the table version used to prepare it.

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
and section. A shared boxed block reserves its complete checked capacity
once and constructs its prefix and suffix directly from the survivor cells.
The physical positions of the removed row are constructed as NULL. The same
copy uses a selected-cell omission strategy for replacement assignments,
which copies only unmodified cells of the edited row. Neither strategy
copies an omitted TEXT value, including any key cell. The copied block
becomes editable only after construction completes. A private block
clears the removed row once in place after gap preparation and needs no copy.
An allocation failure while constructing the survivor payloads discards the
unattached copy and leaves the previous gap map and rows unchanged. Older
snapshots retain the original blocks and translation. Empty results release
their whole row owner.

No-gap lookups use the direct block path. A single gap uses one comparison.
General lookup uses at most `O(log(G + 1))` comparisons with `G <= 64`.
Gap preparation takes `O(G)` work and retained ordinals. A block detach
takes `O(B C + T)` work for `B` rows, `C` cells per row and `T` copied text
bytes, plus the existing section-reference bound. It constructs one
destination cell per physical slot, including unused tail slots, with
`O(1)` auxiliary state beyond the prepared owners and one retained block
on the successor. A failed copy can consume this same bound before reverting
to the unchanged private state. Appending and regular
updates resolve writable logical rows through the same map. File encoding
and reopen use the current logical row count and wire order. The format
stores no gap or lookup metadata.

## Key lookup after deletion

The planner borrows the validated table and its current lookup before any
edit. The deletion ordinal must name a live row in this table. An invalid
owner or ordinal is rejected before locating or allocating a replacement.
The indirect lookup is either a complete live permutation or a shared
pre-deletion permutation with a checked removal map. Only the transaction
may pair the returned lookup with its successor row directory, and it installs
both after all fallible preparation.

- A physically ordered sequence remains strictly ordered. Only the surviving
  endpoints participate in determining whether a BIGINT sequence is dense.
  An empty result has no endpoint or density witness. A singleton is ordered.
- For an indirect lookup with at least two survivors, reuse the admitted
  composite hit rank or locate the unary rank by binary search. Its
  translated entry must equal the deletion ordinal before constructing a
  successor.
- An unmasked permutation of up to 256 rows compacts directly. Transfer the
  disjoint runs around the removed rank to a new owner and map each surviving
  ordinal `x` to `x - (x > deleted)`. This strictly increasing map preserves
  the order and covers every surviving ordinal once.
- A larger or already masked permutation keeps its immutable order owner.
  Insert the deletion into the sorted rank-boundary sequence and decrement
  each later live boundary once. Independently insert the removed original
  ordinal into the sorted original-ordinal sequence. A probe translates the
  live rank through the first sequence and the original encounter ordinal
  through the second. Both coordinates are needed because the original
  permutation order can differ from encounter order.
- Narrowing is checked at the owner boundary through the row cap, which fits
  the unsigned ordinal type. Decrement applies only to values greater than
  the removed ordinal and cannot underflow. The old lookup and new storage
  do not overlap. Transfer does not read or write any partial tail beyond
  its run. Allocation failure rejects preparation with `limit`.

With `R` old rows, `G` gaps and keys of at most `K` bytes, the ordered path
uses two logical row lookups at most, each with `O(log(G + 1))` translation
work, and constant auxiliary and retained space. An indirect unary search
performs `O(log(1 + R))` comparisons, each requiring at most
`O(log(G + 1) + K + 1)` translation and key work. A checked composite hit
rank needs only its two bounded coordinate translations after the probe.
Compaction takes `O(R)` ordinal transfers and `O(R)` retained space on the
bounded short path. A shared permutation takes `O(G + 1)` work and new
retained entries for the successor removal map, with constant extra state
beyond its allocation. These key refinements require no file I/O. Older
snapshots retain the original lookup and its row directory. A vector
implementation must match every result of the scalar map at unsigned
boundaries, for empty and short runs, and across vector tails. An accelerated
default requires paired native measurements for its admitted shape.

Verify first, middle and last deletion, adjacent gaps, repeated deletes,
misses, the cap and fallback, append after deletion, unordered keys, a
pinned old reader, rollback, checked diagnostics, exact reopen bytes and
revisions. Test older bytes through the current decoder. Measure staging,
commit and process memory separately under matched workloads.
