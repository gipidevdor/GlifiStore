# V3 row-directory append planning [I]

- Requirement `GFS-FINAL-PAGED-HTAP-001`
- Authority [ADR 0024](../../adr/0024-final-paged-htap.md) · [Storage v3](../storage-v3.md) · [row-page roles](v3-row-pages.md)
- Implementation [directory append](../../../src/storage/paged/row_append.cpp) · [native witnesses](../../../tests/paged_rows_tests.cpp)

## Owners and mode

The writer borrows one admitted base catalog and proposes one new row-backed
entry for its existing table. The writer owns the proposed row page and binds
the record, slot, table, schema, stable RowId, and successor revision before
planning publication. The planner consumes the base directory root, which is
null when the directory has no entries. It accepts a strictly increasing logical RowId beyond
the rightmost old leaf, including its tombstones. An index, descriptor, catalog,
and root-set revision remain the writer's responsibility.

The writer supplies a bounded pool of strictly increasing fresh tail references
at the successor generation. The row page has a distinct fresh tail reference.
The planner uses a prefix of the pool in physical order, emits no I/O writes,
and does not transfer unused destinations. Physical continuity of the complete
allocation is checked by the composing writer.

## Transitions

| State | Guard and action |
| --- | --- |
| Input | Require a valid committed base anchor, table ID, logical RowId, admitted base directory or null root, and a valid row slot. Require successor version and birth, a fresh row reference, a bounded destination pool, and disjoint increasing successor references. A nonempty directory requires a checked reader. Exhausted generation, address or frame capacity returns `limit`. |
| Descending | Read each rightmost directory node once. Check role, database and table binding, decreasing height and exact child minima. Check immediate child links in each touched branch against the base boundary and observed ancestors. Reject duplicate sibling page IDs. Validate the existing row links in the touched leaf against the same ownership bounds before reusing them. Untouched subtrees retain their admitted base ownership. |
| Witnessed | Require the proposed RowId to exceed the leaf's maximum RowId. A backdated or duplicate RowId returns `conflict`. Compute the split propagation, exact number of new images and new root height. Reject an insufficient pool or a root overflow at the maximum height before encoding. |
| Copying | An empty directory gets a one-entry leaf. An existing leaf with space is copied and extended. A full leaf remains shared and a new right leaf holds the appended entry. Copy each changed branch from the bottom up. A full branch that gains a child moves its rightmost two children into a new sibling and copies the remaining children to the left. Create a higher root only when the old root splits. |
| Prepared | Return the fresh root, private after-images in destination prefix order and exact displaced directory references in old root-to-leaf order. A retained full leaf remains reachable and does not appear among the displaced pages. |
| Rejected | Discard private state and retain the base pages. Corrupt stored links return `corruption`, read errors propagate, and allocation failure returns `limit`. |

## Bounds and refinement

For height `h`, page size `B`, leaf capacity `L`, and branch capacity `F`, the
planner reads at most `h + 1` pages and owns at most `2h + 2` after-images, with
at most 64 images admitted by the maximum height. A split beyond that height
rejects. Each touched node validates its local wire bytes. Branch IDs are
sorted to check uniqueness, and the bounded ancestry is searched for direct
back-links. Work is `O((h + 1) B + h F (log F + log(h + 1)) + L log(h + 1))`.
Private storage is `O(h F + L + (h + 1) B)`, including the after-images. An
empty directory uses one image and no reads. The algorithm performs no
retries or traversal of the untouched subtrees.

The old root still resolves its original rows. The new root resolves every
old RowId and the exact successor entry. Copied branch minima equal the
referenced children's minima, and the split remains to the right of every
old sibling. The caller must recheck the committed base under the writer
authority and account for reachability, readers and recovery before reusing
any displaced page. This planner does not publish a root or change the wire
format.

Native witnesses should cover the empty and nonfull paths, leaf and branch
splits with shared old pages, root growth, height exhaustion, invalid
placement, malformed fences, and read failure. A committed table insert also
needs exact index insertion and verification of the full WAL transition.
