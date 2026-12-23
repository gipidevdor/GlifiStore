# V3 order-statistic row directory

- Bounded implemented refinement of `GFS-STORAGE-001`, `GFS-TX-001`,
  `GFS-V3-ROW-OPS-001` and `GFS-FINAL-PAGED-HTAP-001`.
- Composition [compact directory leaves](v3-compact-row-directory.md),
  [row-directory packing](v3-row-directory-packing.md),
  [right-edge append](v3-row-directory-append.md),
  [directory cursor](v3-row-cursor.md),
  [catalog reader](v3-catalog-reader.md),
  [sparse transaction write set](v3-sparse-transaction-write-set.md) and
  [reclamation](v3-page-reclamation.md).

The [counted directory decision](../../adr/0091-v3-counted-row-directory.md) adopts the
checked wire refinement and bounded rank operation described here. Native
qualification constrains accelerated use. The implemented fixed-work
gapped primary-key UPDATE profile remains available under its existing
proof. Exact live encounter rank extends that row-backed profile to variable
replacement work on equality and bounded key intervals. General gapped
segment placement remains open. Existing directory modes
and ordinary statement traversal remain admissible.

## Logical operator

An immutable table generation owns the ordered relation of stable RowId,
row version and checked location. Its live sequence excludes tombstones
and contains record and segment locations. For one live RowId `x`, its
zero-based rank is the number of live identities strictly smaller than
`x` under the same retained directory owner. A missing or tombstoned
identity has no live rank. Row values, including SQL NULL, have no effect
on this coordinate. The absolute high-water RowId may exceed the live
count and does not establish a rank in a fragmented directory.

Define the live count of a leaf as the number of checked non-tombstone
entries. The count of a branch is the sum of its children's live counts.
For ordered disjoint child ranges, concatenation preserves encounter
order and addition composes counts associatively, with zero as identity.
The operator returns an exact checked live locator, with an optional
rank proof, or the ordinary miss/error outcome. Page validity and row
payload verification remain separate from cardinality and rank.

The formula for one private transaction with `K <= 256` net sparse key
edits is the checked base rank plus earlier inserted identities minus
earlier deleted original identities. At an appended RowId beyond the
base high water, the entire exact base live count is the initial prefix.
Deleting and reinserting a key uses two distinct identities. An update
that preserves RowId changes neither the base prefix nor the live count.
The final coordinate must be within the exact current private live count
and derived from the same immutable base owner and accepted edit set.

## Paged representation

The existing `GVD3` 16-byte directory prefix identifies height, count,
table identity and the admitted encoding mode at byte 7. Existing
mode-0 branch and mode-0/mode-1 leaf bytes retain their current geometry.
Mode 2 denotes an internal counted node. Each entry is 32 bytes in
little endian, containing its existing lower fence (`u64`) and complete
qualified child reference (ID and birth, each `u64`), followed by an
inclusive cumulative live count (`u64`) through this child. The first
entry includes its own child's count. The difference between consecutive
prefixes is the corresponding child's count, and the final prefix is the node's
total. The first preceding prefix is zero. Zero-count subtrees are
representable because an admitted leaf may contain only tombstones.

The checked prefix, exact page payload extent, positive strictly ordered
fences, child identity and birth, role and height, and ordinary reference
constraints are retained. The nondecreasing cumulative counts permit
checked subtraction. Each count is additionally bounded by its proven
child identity interval when the exclusive upper fence is present, and by
the bound table high water at its final inherited interval. Adjacent
child minima define disjoint ordered ranges. The maximum possible live
count for an inclusive high water is computed using subtraction before
addition. SQL binding enforces the existing maximum live-row count.
Counted branches above leaves can reference either admitted leaf mode.
For a complete counted internal tree every internal child is counted.
An older mode-0 branch can remain a valid directory ancestor; no complete
rank promise follows from that branch. Unrecognized modes reject under
the ordinary checked page contract.

With 16,320 payload bytes the counted branch fanout is 509, compared
with the current 679, and the compact leaf capacity remains 494. A bulk
build of one million live entries takes 2,025 compact leaves, four
counted branches at the next level and one root. The current uncounted
geometry takes three branches at that level and one root. The counted
geometry adds one 16 KiB page for that full table before any allocation
reuse, while keeping the same two internal levels. A wire refinement
retains old V3 input compatibility through explicit mode selection;
earlier implementations without mode 2 reject its reached pages.

## Count validation and proof ownership

The native file owner and a registered retained RootEpoch authorize
checked immutable page reads. Encoded counts and page CRCs establish
their geometry and byte integrity. Exact subtree cardinality additionally
requires equality with the actual children, including subtrees skipped
by a point traversal. Two unequal false sibling counts can preserve the
root total while changing a row's rank. The total alone therefore cannot
establish an exact prefix against untrusted file bytes.

A rank authority identifies the actual native file and registered
RootEpoch owner, exact table identity, directory root `PageRef`, applicable
descriptor coordinates and verified live count. A retained cache uses
the existing weak epoch association; an active borrower holds the exact
strong owner for the operation. Caching a proof creates no permanent
pin on an otherwise retired generation. It is published only from either
of these completed operations.

- A complete checked `TableScan::walk_directory` under the existing
  catalog measurement/verification path compares each encoded child
  claim against the difference in actual live visits before and after the
  complete child traversal. Validate counted internal descendants and
  the root live total. Preserve the existing reached row, index, locator
  and callback errors while checking the new count metadata on successful
  child completion. Publish any proof only after the whole admitted
  catalog and applicable key proof succeed. This can fuse count
  verification with `measure_paged_catalog` on cold mutation admission,
  without adding a separate page traversal.
- A canonical SQL construction or mutation plan binds the same exact
  predecessor authority and derives certified counts for every emitted
  branch from checked child counts and leaf content. Any preserved
  directory root or subtree keeps its existing qualified immutable
  references. Only an acknowledged publication through the actual native
  owner can install the successor proof. A logical `PagedCatalogExtent`
  footprint without directory lineage or an unverified raw commit cannot
  install this authority. Rebase, consolidation and metadata-only revisions
  must match the exact retained directory/reference ownership before
  transferring a proof to a successor epoch.

The proof carries bounded metadata per eligible table. It owns no
table-sized count map. A stale anchor, unmatched descriptor or different
actual epoch owner declines rank admission. It is possible to transfer
an unchanged directory's verified count authority to a registered
successor retaining exactly the same qualified root and valid table
binding. This transfer must be part of the checked canonical publication;
the numerical equality of generation descriptors alone is insufficient.
An older epoch retains its own authority as long as it remains registered
and owned. Neither a rejected construction nor a failed speculative
read installs a proof.

The raw directory lookup and verification routes retain their ordinary
reachability and first-error contract. A raw commit validates its
existing frame and boundary scope and supplies no rank authority. Recovery
continues to validate the existing admitted WAL and native root boundaries.
A reopened owner has no process-local rank authority until the complete
checked table/catalog traversal verifies the counted directory. The
reclamation graph reaches every referenced child and can check the same
count equality at successful subtree completion while marking physical
addresses. Count claims alone never authorize reuse or establish absence
from the graph. The existing recovery and reclamation obligations for
old references, pinned owners and indeterminate writes apply unchanged.

## Guarded transitions

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Private ascending row entries in a complete bulk build | Encode ordinary compact leaves with their actual live counts. Combine ordered child counts with checked addition and emit counted branches. Update every frame/extent preflight using counted branch capacity. | Exact directory relation and a construction witness for its future acknowledged root, or ordinary pre-arm rejection. |
| Existing checked tree, append | Retain earlier checked children and count lineage; derive the rightmost leaf's actual count and the new live row's one-unit contribution. Retain the old complete leaf when the original append split rule requires it. Derive each emitted branch prefix from its exact ordered children and propagate any split. | The original append relation and exact count delta. Existing branch mode determines capacity and split planning. An old uncounted branch can keep its format and unproved rank status. |
| Existing checked tree, point update | Validate the reached predecessor version and locator. The replacement row is live at the same identity. Derive the new leaf count and each copied branch from the verified old edge and unchanged sibling counts. | Same live sequence and zero count delta. Any reached contradiction rejects before publication. |
| Existing checked tree, keyed erasure | Validate the existing live row and replace its locator with a tombstone. Derive the leaf count with one fewer live entry and propagate that exact decrement through copied ancestors. Retain a zero-count subtree when the existing directory shape retains its tombstones. | Original RowId history and one fewer live identity. No unsigned underflow or deletion from a dead row is admitted. |
| Bounded multipoint path-copy | Partition exact sorted edits by the existing checked fences. Verify predecessor rows and compute each changed child count once. Preserve all unchanged sibling authorities. Reconstruct prefixes and split/extent bounds with original append or rewrite geometry. | Same ordinary net edits, exact live counts and retained qualified links. For an unchanged-key replacement batch the aggregate delta is zero. |
| Whole-table rebuild, filtered operation or consolidation | Derive the complete new directory counts during its existing ordered builder, or preserve the exact old directory authority when only metadata changes. | Same checked logical relation and placement semantics. A full rebuild can upgrade earlier branch mode. |
| Ordinary tree or an unproved count | Keep ordinary directory selection and mutation with no exact rank result. Existing mode-0 branches are retained when their children's exact count lineage is unavailable. | No newly asserted rank. The existing dense and fixed-work mutation proofs remain eligible independently. |
| Qualified rank lookup | Borrow the proof for its exact registered owner and table, use the ordinary primary-index row selection, and accumulate checked preceding cumulative counts while following the same directory path. On the exact leaf slot compute the actual non-tombstone prefix and verify the live locator and payload. Validate every reached counted edge against the child total and compare the final rank with the verified live count. A single leaf can supply its complete local rank under the same checked owner. | Exact rank and row of the same stable identity, or the original point/ordinary fallback result. Read no sibling payload solely to derive rank. |
| Retained native point memo | Reuse a prior rank only with its exact qualified rank, row, directory proof and owner and the ordinary point-budget admission. A point memo that has no checked rank cannot synthesize one. | The same owning row and rank or the ordinary checked point route. |
| Optional proof or geometry declines | Discard provisional rank and retain the ordinary checked point or complete scan route. Do not charge a speculative logical UPDATE prefix or report another assignment's error. | Original accepted shape, miss or first reached failure. Existing merged-source and ordinary paged staging handle unresolved ranks without fabricating a coordinate. |
| Acknowledged commit or incomplete/complete recovery | Apply the existing canonical full after-images, WAL and root publication contract. Never retain a rejected or previous-owner rank as a successor proof. | Stable logical result, ordinary rejection or indeterminate outcome, with a proof only where the actual owner has been qualified. |

Every bulk directory frame calculation, including append/replacement,
filtered deletion, update and consolidation, must select the exact
emitted branch geometry before reserving frames. The existing bounded
point-append destination formula continues to reserve its maximum depth
and split count, with actual branch capacity read from the reached mode.
Copying an old uncounted branch must not silently narrow its capacity or
invent sibling counts. An explicit complete rebuild is the migration
path for such an existing tree. Earlier valid mode-0 pages can coexist
with counted branches in retained generations and on ordinary paths.

## SQL work, placement and failure order

For the admitted unary nonnullable BIGINT primary-key equality, the
ordinary UPDATE evaluates the same fixed three-unit predicate per live
row in encounter order. With `N` live rows and exact zero-based hit rank
`r`, the optimized route charges `3(r+1)` before the ordinary replacement
evaluations and `3(N-r-1)` after them. The same binding, assignment order,
value coercions, simultaneous replacement semantics, parameter check and
catalog footprint limits govern the result. A miss or NULL argument
charges `3N` and evaluates no replacements. All arithmetic uses the
existing admitted statement limits. The proof is needed for variable
replacement work or any case where moving a fixed predicate charge could
reorder work exhaustion and a reached scalar failure. The implemented
fixed-cost BIGINT/NULL scalar RHS profile separately proves when the
whole predicate and replacement bound fits and can omit an exact rank.

For the admitted two-sided BIGINT primary-key interval the existing
bounded enumeration visits at most 64 candidate signed keys. It owns
the exact hits before evaluation, orders them by stable RowId, and
checks that all supplied live ranks are strictly increasing and in the
private live extent. For consecutive matched ranks `r[j]`, each original
predicate consumes its fixed seven-unit charge in encounter order.
Charge `7(r[0]+1)` before the first matching assignment, then
`7(r[j]-r[j-1])` before each subsequent matching assignment and the
remaining `7(N-r[last]-1)` after the last. The ordinary replacement
semantics and text allowance remain intact. An empty set charges `7N`.
The previous fixed-work shortcut remains available under its separate
full-budget proof if a speculative rank is unavailable. Otherwise the
ordinary traversal settles the statement. A point rank read uses the
already verified primary row's RowId and a separate bounded directory
path. It installs no authority on failure. A private array retains at
most 64 successful base ranks for the prepared statement and stores a
needed original rank with the accepted private edit.

For a segment-owned row, compare its actual logical segment ordinal
against the exact live rank where the existing consolidated-prefix
contract requires this relation. A gapped RowId is independent of that
ordinal. The ordinary segment manifest, row/version witness and column
ownership remain necessary. This refinement establishes no new shape
admission for mutation of a segment-backed table. Other sparse mutation
restrictions, including physical prefix transitions, remain subject to
their separate design and verification requirements.

The existing row-visit allowance counts all reached directory entries,
including tombstones, whereas logical live rank excludes them. A counted
prefix cannot substitute for that allowance. The first refinement uses
rank during admitted point and bounded primary-interval operations over a fully
verified source. Any future rank-window or ordinal-select optimization
that skips a complete directory visit requires a separate accounting and
first-error proof, potentially including cumulative entry counts. It
must not use live counts to bypass reached page validation or ordinary
observable work.

## Bounds and future run compression

Let `h` be the internal directory height, `B` the maximum admitted
branch fanout, `L` the logical entries in one leaf, `P` the directory
pages, `R` the live rows, `D` the dead entries, and `K` the bounded
private edits. The lower bound for an uncached exact lookup is its
reached tree path and the selected record/segment bytes. A counted rank
lookup adds at most constant checked prefix work per reached branch and
`O(L)` bounded leaf prefix work. The ordinary node opening validates
all of its slots and page bytes, giving `O(Bh + L)` coordinate work
plus checked envelope bytes on the reached path. It reads `h+1`
directory pages in a separate rank traversal following the checked point
read, with no sibling or full-directory I/O for rank itself.
The bulk-built near-full tree has height proportional to `log_B(R+D)`
outside the leaf scale, while a valid adversarial tree whose minimum
internal fanout is two has an independent `O(log_2(R+D))` height bound
and the existing absolute height cap of 32. The lookup retains at most
the ordinary path/scratch pages and constant rank accumulators; a private
transaction adjusts the result in `O(K)` time and constant extra
coordinates using its already owned bounded edit set.

For a bounded interval of `M <= 64` candidate keys, ranking its hits
adds at most `O(M(Bh+L+K))` coordinate work and `O(Mh)` directory-page
reads to the existing point enumeration and bounded `O(M log M)`
encounter-order arrangement. The per-statement rank array is bounded by
`M`. The actual chosen tree and resource limits govern all reads. Logical
predicate debit retains its original `O(N)` amount, while physical
evaluation can skip rows under the completed source authority.

Cold verification visits `O(P)` directory pages and the same `R+D`
entries as the existing catalog verification, with one count comparison
per checked child. It adds `O(h)` small counters at most and no page
I/O when fused into that traversal. Canonical bulk writing aggregates
all known child counts in `O(P+R+D)` work, storing the existing bounded
leaf buffer and parent-level builder state. Point append/update/erase
copies `O(h)` directory pages, with checked prefix reconstruction
`O(Bh+L)`, and existing worst-case split propagation. A batch of `K`
disjoint point edits still touches at most `K(h+1)` directory nodes,
with the original path partition and alias-qualification work. The
native image owner and WAL limits remain authoritative. Fallback on a
missing proof retains the ordinary paged traversal and private staging
cost; the optional proof check adds only bounded owner/coordinate work
before it. The model introduces no per-row resident rank index.

Direct publication routes carrying an unchanged directory may reuse an
earlier exact reference proof; a route that changes the directory without
transferring lineage declines the optional rank until another complete
check. Full construction and the checked sparse working-catalog commit
install successor proof metadata only with the acknowledged owner. A
transaction prepared from a counted predecessor can retain ranks of
unchanged keys during an admitted row rebase because membership, stable
identities and live count are unchanged. The optional group publication
uses the same checked sparse directory path and proof transfer.

A future durable run-compressed row-directory leaf may represent a
checked sequence of consecutive RowIds and compatible physical locators
with fewer wire slots. Such a leaf must expose the same exact logical
live count, the rank of a reached live identity, exact RowId interval,
version and location semantics. Counted branches compose those logical
counts independently of the number of encoded leaf runs. The compressed
codec must check run bounds and order before using derived identities or
locations, and distinguish live runs, individual sparse locations and
tombstones. Its path-copy, split and preflight rules must preserve the
logical expanded count even when physical run geometry changes. An
admitted direct rank within a fully qualified live run could avoid
scanning individual expanded entries. Fragmented input retains a bounded
ordinary representation and the same rank contract. Durable run
compression requires its own wire model and ADR; it is not a dependency
for admitting the counted branches described here.

## Verification obligations

Witness independent canonical branch bytes, mode and exact extent,
zero-live subtrees, live/dead entry distinctions, maximum RowId and
checked prefix arithmetic. Reject forged child counts with a preserved
root total after complete validation, malformed counted/uncounted
transitions, bad fences, unexpected heights, stale epochs and wrong
owners. Compare exact rank and locator for dense, highly fragmented and
gapped identities, first/last rows, tombstones and absent keys against
ordinary complete traversal. Exercise both historical branch/leaf modes,
new counted branches, old/new capacity split boundaries, append, update,
erase, disjoint multipoint overlays, complete rebuild and unchanged
metadata publication, old snapshots, private insert-delete-reinsert,
rebase, rollback and reopened owners. Test allocation and I/O cuts,
incomplete and complete redo, and reclamation with pinned owners using
the ordinary checked authority. No proof survives a rejected publication.

Compare variable RHS work/first-error results near the ordinary statement
budget, including no-match/NULL keys, competing arithmetic/coercion and
parameter-count errors, and the exact segment prefix ordinal. Qualify
lookup and mutation separately, with warm constructed proofs, cold
verification, short and adversarially shaped tables, compatibility
fallback, consolidation and all native persistence/fault controls. Record
main/WAL extent, latency, throughput, peak RSS and retained proof bounds
against the actual preceding source before enabling an accelerated
default. Existing fixed-cost mutation and ordinary fallback remain the
reference strategies during qualification.
