# Paged catalog path copy for a row revision [I]

- Requirements GFS-V3-ROW-MUTATION-COW-001 and GFS-FINAL-PAGED-HTAP-001
- Authorities [final paged storage](../../adr/0024-final-paged-htap.md),
  [row replacement](v3-row-update.md) and [storage contract](../storage-v3.md)
- Implementation [name tree planner](../../../src/storage/paged/catalog_tree.cpp)
  and [composed row publication](../../../tests/paged_row_update_tests.cpp)

The bounded row replacement produces a fresh row directory. This planner
composes that output with the name tree and table descriptor. Its only mode
binds one existing table's stable name and identity to a new descriptor with
the replacement directory and successor revision.

The calling writer retains the admitted base anchor, base name root and a
reader for that immutable owner. It binds the requested name to the expected
table ID and descriptor reference. A previous descriptor reference is a
revision witness under the same base. The writer reserves the new row
directory, descriptor and name path from one private tail allocation. The
row planner is responsible for the new directory's role and transitive links.

| State and guard | Action and result |
| --- | --- |
| Input | Check name extent, base anchor, nonzero expected table ID, base-scoped expected descriptor, next generation and fresh references. Reject overlaps or out-of-order destinations before reading catalog pages. |
| Descending | Use the checked lookup routing, including inherited fences, name stream ownership, canonical mixed ordering and decreasing node height. Once the root yields a route, require exactly its height plus two destinations. Capture the selected slot of each routed node and that node's checked bytes. |
| Witnessed | Require the selected leaf's table ID and descriptor reference to equal the expected binding. Read and validate that descriptor using the same schema and direct-reference checks as point lookup. A missing or changed binding returns conflict. Require an existing row directory. |
| Preparing | Change the decoded descriptor's revision and row directory. Encode the new descriptor, then each captured node in root-to-leaf order. Copy the checked body verbatim except for one fixed-width reference per node. Branch references lead to the next copied node. The selected leaf reference leads to the new descriptor. |
| Prepared | Return the fresh name root, the descriptor and path after-images in destination order, and the exact displaced descriptor and path references. The writer may compose these with row, root-set and allocator images for the existing WAL protocol. |
| Rejected | Discard all private images. Keep the current catalog and old pages. Propagate checked read and corruption failures. Bound allocation failure by the existing limit outcome. |

The writer retains the proof that the new directory belongs to this table
and successor generation. The output introduces no retirement authority.
Displaced pages require the current reachability, reader and recovery
witnesses before reuse. A complete plan needs a fresh root set and any
required allocation transitions. File publication must validate the current
base under the existing writer authority.

The selected slot, node role and payload extent come from the checked base
view. A successor tail reference cannot collide with any child, schema
witness or other descriptor in a copied body. This keeps all name bytes,
stable IDs, separators, schema witnesses and non-routed references exact.
The existing page encoder establishes envelope, zero padding and checksum.

The walk reads one name node per depth plus one descriptor. Each mixed node
may check its adjacent names, two fences and logarithmically many probes.
For node slot counts `m_i`, a fixed page size `B` and maximum name byte
length `L`, validation and comparison cost is bounded by the sum of
`O(B + m_i log m_i + (m_i + log m_i) L)` over the path. Each ambiguous
comparison reads at most 65 fixed schema chunks per operand. Path copying
costs `O(h B)` time and private storage over `h` visited nodes. At most
33 name images and one descriptor image are returned. The original form of
point lookup retains just its scratch page and bounded fence buffers. The
planner performs no durable write or retries.

Verify old and successor exact data through the file authority, untouched
siblings among branches and within a leaf, stale descriptors, bad extents,
corrupt inherited fences, checked reader failures and schema-backed names.
