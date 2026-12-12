# V3 BIGINT primary-key insertion planner [I]

- Requirement `GFS-FINAL-PAGED-HTAP-001`
- Authority [ADR 0024](../../adr/0024-final-paged-htap.md) · [primary index roles](v3_primary_index.md)
- Implementation [insertion planner](../../../src/storage/paged/primary_insert.cpp) · [native witnesses](../../../tests/paged_primary_index_tests.cpp)

## Scope and owners

The planner prepares one insertion into the existing typed v3 [primary index](../storage-v3.md) for a BIGINT primary key.
The caller owns an admitted base `Anchor`, a table/schema/key-column binding, an immutable page reader and the row identifier of the separately staged row. The plan owns the successor index root, private page images and displaced index references. A null index root represents an empty index. Each invocation produces at most one unpublished successor from its admitted base.

Destinations form a strictly increasing reservation list above the base high-water mark, all at the next generation. The plan consumes a prefix in leaf-to-root order, with left then right images at a split. The caller owns remaining reservations, combines this plan with the matching row, directory and catalog updates, and publishes them through the ordinary transactional WAL authority. Displaced pages stay available to old roots until the existing retirement protocol admits reuse.

## Guarded states

| State | Guard and transition | Failure outcome |
| --- | --- | --- |
| Input | Check anchor identity and extent, binding, reader, positive row ID, root shape and reservation order. Bound total reservations by the maximum supported height. | `invalid_argument`, `unsupported` for a non-BIGINT binding, or `limit` at required capacity bounds. |
| Read | For a nonempty root, trace one route by signed key order. Admit index pages only within the base extent and generation. Verify type binding, exact incarnation, height, inherited lower and exclusive upper fences and local child references. A key smaller than the root minimum takes the first edge at every level. | Return the first checked read error, or `corruption` on a broken route. |
| Validate copied links | After a successful route, index its physical page IDs in bounded scratch space. Inspect the direct child edges retained by copied ancestors. The routed edge will be replaced; every other edge must remain distinct from all pages on the path, regardless of birth. A route of at most one branch already has this witness from its local checks. | `corruption` before duplicate-key and reservation checks if a retained edge aliases the displaced path. No new read or private image is needed. |
| Check | Verify exact uniqueness in the selected leaf. Compute the private image count from leaf and ancestor occupancies and admit the reservation prefix and successor height. | `constraint` on an existing key or `limit` when the replacement cannot fit. |
| Prepare | Insert the key and row ID in signed order. A full fixed-width node splits near its midpoint. Replace the selected edge with the new child minima, preserving every other edge. Two replacements at the old root require a new root. | Return a checked codec error or `limit` on failed allocation. The base remains unchanged. |
| Return | Transfer the owned private images, root and displaced path to the caller. | Publication and recovery remain the caller's responsibility. |

## Invariants and bounds

- The planner reads immutable base bytes. An admitted successor has exactly one new key. Its checked path uses the same order, binding and incarnation rules as lookup. Child intervals remain disjoint. The changed minimum propagates to all copied ancestors on the first edge.
- A copied direct edge cannot retain a page from the displaced path. Routing checks can rule out earlier ancestors at read time. The completed path is needed to rule out a sibling edge that points to a later descendant. The leaf's parent already checks every immediate child for duplicate physical IDs, self links and links to ancestors. These checks cover retained direct edges; descendants of unrelated subtrees are outside this bounded insertion witness.
- Leaf and branch capacities follow `(payload bytes - header bytes) / (slot bytes + 8)`. Growth to an unsupported height is rejected before emitting images. At most two images per old level and one new root are needed. An empty index emits one leaf.
- For `h` visited nodes and `f` maximum fanout, the cold traversal performs at most `h` page reads. It takes `O(h (f + h) log f)` time, including the bounded duplicate-child and ancestor checks per branch, and keeps at most `O(h f)` decoded slots. Completed-path validation adds `O(h)` scratch IDs and at most `O(h log h + h f log h)` comparisons, using only the captured child descriptors. Reservation validation is linear in the supplied, bounded reservation count. The private images retain `O(h * page bytes)` bytes. Encoding and the leaf insertion take linear work in the copied slots. The same bounds cover full nodes, negative keys, skewed keys, exhaustion and failed preparation.
- Check duplicate keys, malformed routes, retained-edge aliases, insufficient reservations and height outcomes as well as root splitting and exact signed descent. Verify that a failed routed read still wins and a retained-edge alias takes no off-path read. The witnesses should traverse both the old and new roots. Integrated durability and capacity have separate acceptance gates.
