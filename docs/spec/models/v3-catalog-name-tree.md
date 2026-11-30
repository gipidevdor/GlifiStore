# V3 catalog name tree [I]

- Requirement `GFS-FINAL-PAGED-HTAP-001`
- Authority [ADR 0030](../../adr/0030-v3-typed-pages-and-offline-publication.md) · [Storage v3](../storage-v3.md) · [Table descriptors](v3-table-descriptor.md)

## State and modes

`Q = {Input, Encoded, Root, Node, Descriptor, Found, Absent, Rejected}`.
Encode mode produces a private immutable page image. Lookup mode borrows an
authorized anchor and its catalog root. A caller supplies checked reads for
that snapshot. The reader can use one open file or an overlay of inspected
base pages and private target images. Staged lookup authorizes each reference
against the candidate anchor. A successful staged lookup carries no durable
authority. File serialization and lifetime follow the storage owner contract.

The SQL parser supplies canonical names. Unquoted names use its ASCII case
fold. Quoted names preserve the decoded bytes. The tree compares exact
nonempty byte strings in unsigned lexicographic order, including case,
embedded zero bytes, and arbitrary high bytes. A null catalog root represents
an empty catalog. An inline leaf cell can hold a name of up to 16,284 bytes.
A page may need fewer names or shorter branch fences to fit its slot
directory and key bytes. Version 2 additionally admits names
through the full legacy 1 MiB domain using the existing immutable schema
stream. The writer may choose a schema-backed representation for names longer
than the stored 32-byte prefix. The inline-only representation keeps its
version 1 bytes.

## Exact body bytes

The catalog envelope holds a body whose first eight bytes contain ASCII
`GVC3`, one version byte (`1` or `2`), one height byte (`0` for a leaf and `1` to
`32` for a branch), and a `u16` cell count. Integers use explicit little-endian
order. A leaf has at least one cell and a branch has at least two cells.

| Body cell offset | Bytes | Leaf | Branch |
| ---: | ---: | --- | --- |
| 0 | 2 | Name start in body | Lower-fence start in body |
| 2 | 2 | Name byte length | Fence byte length |
| 4 | 8 | Positive stable `TableId` | Child page ID |
| 12 | 8 | Descriptor page ID | Child page birth |
| 20 | 8 | Descriptor page birth | End of cell |

The cell directory follows the header. Names follow the directory in cell
order with no gaps, overlap, or tail bytes. Keys within a node strictly
ascend. Referenced pages have positive ID and birth, use another physical
ID, and have birth at most their containing page's birth. The snapshot
anchor bounds the IDs and generations of visited pages and local references.
Child or descriptor pages can have the same birth as their containing page.
Physical references within each node are distinct. A leaf also has distinct
stable table IDs. The writer must prove uniqueness across separate leaves.

A mixed node sets its version byte to `2` and has at least one schema-backed
cell. Its name-length field tags a schema-backed cell with the high bit and
stores `68` in the other bits. Untagged cells retain their exact inline
encoding in either node version. The 68 stored bytes hold the schema `PageRef`
at offset `0`, its positive stable `TableId` at `16`, positive schema version
at `24`, `u32` name byte length at `32`, and the first 32 exact name bytes at
`36`. The recorded name length is in `[33, 1048576]`. The leaf table ID
matches its key's schema owner. The schema reference has the same incarnation
and snapshot bounds as other page references. The full name starts immediately
after the checked schema definition's eight-byte prefix. A branch fence may
borrow the same schema owner as a leaf key or another level's fence. Different
cells of a single node use distinct schema page IDs.

## Guards, transitions, and outcomes

An invalid owner, empty key, malformed reference, or inadmissible encode
ordering returns `invalid_argument`. A valid node shape that exceeds inline
page capacity, a name beyond the legacy domain, and exhaustion of the explicit
name materialization budget return `limit`. Decoder mismatches, bad extents,
unexpected roles, and invalid stored references return `corruption`. Lookup
propagates page reader failures.

At a branch the greatest lower fence at most the query selects a child.
A query before the first lower fence returns `Absent`. The child's minimum
equals the selected lower fence. Its greatest key must be strictly below the
exclusive upper fence, if present. A branch without a following sibling
retains its inherited upper fence. A child has height exactly one less than
its parent. Decode checks identity, full physical incarnation, and catalog
role for every visited node. A lookup needs at most 33 node reads and one
descriptor read. The traversal owns one reusable node scratch image and two
bounded fence buffers. A mixed-node lookup validates adjacent keys with the
same ordering used for routing. Decisive stored prefixes need no schema I/O.
Tied prefixes compare in fixed-size schema chunks and use at most two chunk
images, with no allocation proportional to stored key length. Identical name
witnesses can compare equal by reference. The checked chunk cursor verifies
the database identity, full incarnation, owner, stable definition extent,
contiguous chunk offsets, and exact recorded name length and prefix. It never
reads beyond the named byte extent. A cursor can read at most 65 schema pages.

At a leaf the exact key resolves a descriptor reference and its expected
stable `TableId`. An exact match reaches `Found` after the descriptor passes
its own typed check against the same snapshot. A schema-backed matching key
also binds to the same schema reference and version as the descriptor. A leaf
miss returns `Absent`.
The result owns its descriptor values. It cannot borrow overwritten scratch
or open a new persistence authority.

## Refinement obligations

The [native witness](../../../tests/paged_catalog_tree_tests.cpp) authorizes
and resolves same-generation staged branch, leaf and descriptor pages and
obtains the same result after file reopen. It also checks exact bytes, key
order and case, a full 1 MiB binary name, branch boundaries, inherited
fences, schema name bounds and owner identity, and failed descriptor
admission. The materialization witness consumes exactly 65 chunks for the
maximum name and the ordering witness stops at the first differing chunk.
Whole-catalog closure, key-to-table uniqueness across leaves, schema stream
binding, writer path copying, SQL activation, and atomic publication and
recovery of that SQL authority require independent verification. A complete
graph verifier consumes every schema-backed name under its output budget,
authenticates prefixes even if a point lookup needs no suffix comparison,
checks exact lower and upper fence bytes, and retains schema references still
owned by copied branch fences before allowing any reclamation.
