# V3 primary index [I]

- Requirement `GFS-FINAL-PAGED-HTAP-001`
- Authority [ADR 0030](../../adr/0030-v3-typed-pages.md) · [Storage v3](../storage-v3.md) · [Row identity and indexes](../final-htap-integration.md#row-identity-and-indexes)
- Implementation [codec and view](../../../src/storage/paged/primary_index.cpp) · [lookup and interfaces](../../../src/storage/paged/primary_index.hpp)

## States and guards

The control states are `Q = {Input, Encoded, Checked, Descending, Located, Absent, Rejected}`. The entry states are input to an encoder or decoder, or a requested lookup bound to a pinned snapshot. Encode, decode and point lookup are separate modes. The caller owns the input values and the snapshot throughout the call. An encoded image owns its page bytes and carries no publication authority.

- An empty index has a null root and contains no entries. Index operations receive a table identity, schema version and the admitted scalar or BIGINT pair binding. The stored node must carry the matching binding and an admitted representation version. The scalar versions use binary TEXT collation.
- A node moves from an input list to an encoded image only when its keys belong to the bound type, the list fits one page and each adjacent key compares strictly greater than its predecessor. Leaves require at least one entry with a nonzero row identity. Branches require at least two child lower fences. References have a legal page ID, a nonzero birth at most the parent birth, and a distinct ID from the parent.
- A node moves from available bytes to a checked view only after the outer V3 page identity and kind, inner binding, exact extent, every slot, canonical key representation, strict key order and node role agree. A view borrows the caller's immutable page image. Requesting the key at an ordinal outside the checked count violates the view's caller precondition.
- For a present root, a point lookup validates the probe and reads one checked node at each level. It chooses the last fence at or below the probe. A descent must decrease the height by one, match the selected lower fence exactly and keep the visited node's last key below any inherited upper fence. An empty root, a probe below the root's first fence or a leaf miss returns an absent result.

## Representation and bounds

The node payload starts with table identity and schema version as little-endian 64-bit values, entry count as a 16-bit value, height and key type as bytes, representation version as a 16-bit value, and a role-specific 16-bit value. Version 1 reserves zero in the last field. Type tags are 1 for BIGINT, 2 for REAL, 3 for TEXT, 4 for BOOLEAN, 5 for DATE, 6 for TIMESTAMP, 7 for DECIMAL, and 8 through 12 for clock, zoned and interval types. Height 0 denotes a leaf. Height is bounded at 32. [ADR 0035](../../adr/0035-sql-time-and-interval-encodings.md)

Each slot gives the key's 16-bit payload offset and 16-bit length. A 64-bit row identity follows in a leaf. A little-endian 64-bit page ID and birth follow in a branch. Packed keys immediately follow the slot array in slot order and occupy the remaining payload. Every byte belongs to a header, slot or key.

BIGINT uses signed 64-bit order encoded in two's complement little-endian. REAL uses finite IEEE binary64 numeric order. Both signed zero inputs encode as positive zero. TEXT uses unsigned byte lexicographic order, including empty strings and embedded zero bytes. BOOLEAN orders false before true and accepts one byte containing 0 or 1. Null keys and mismatched types fail admission. The inline TEXT budget fits four maximum-width branch entries. Longer TEXT keys use the external representation.

Temporal and interval keys compare their checked signed coordinates. DECIMAL
keys compare exactly across scales and encode a reduced coefficient and scale.
[ADR 0034](../../adr/0034-sql-temporal-decimal-types.md) defines their byte widths
and canonical domains for its types. [ADR 0035](../../adr/0035-sql-time-and-interval-encodings.md)
extends the type map.

### Two-member BIGINT tuple representation

Version 3 extends the same primary tree to exactly two nonnullable BIGINT
members in declared key order. It uses tag 13, degree 2 in the final header
field and 16 bytes per key, with the same leaf and branch geometry. Both
members compare in signed lexicographic order. The complete schema binding
identifies the member ordinals. It admits no external key slots. Scalar
bindings cannot interpret tuple nodes. The leaf capacity is 582 and the
branch capacity is 452. All existing scalar versions retain their semantics.
The tuple mode's state transitions, whole-graph and SQL lookup proof
obligations are defined by the [BIGINT pair model](v3-bigint-pair-primary-index.md)
and [ADR 0095](../../adr/0095-v3-bigint-pair-primary-index.md).

## Outcomes and refinement obligations

- Input shape errors, duplicate leaf keys and capacity violations return distinct invalid argument, constraint or limit outcomes. Malformed stored nodes and broken visited edges return corruption. Read failures propagate. A rejected operation supplies no image, checked view or match.
- Encode and decode use bounded slots, checked extents and explicit little-endian access. Point lookup holds one index image, bounded key fences and scratch for external comparisons. The reader must fill the image for the requested V3 reference or return an error. Replacing the scratch image invalidates all views into it. Assuming each read returns, lookup performs at most 33 index-node reads and terminates. The operation has no retry or cancellation state.
- The caller pins a consistent root and resolves a located row identity through the same snapshot's row directory. Whole-graph verification must visit all edges, establish reachability and resolve every indexed row to its matching typed value. Point lookup checks its visited path.
- [Native witnesses](../../../tests/paged_primary_index_tests.cpp) cover signed, floating-point, text and Boolean ordering, canonical bytes, duplicate admission, capacity, malformed bound nodes, branch routing, checked fence propagation and an absent result. These witnesses exercise implementation properties under bounded fixtures.

## Fixed-width BIGINT node validation

The existing representation-1 BIGINT node has exactly eight bytes per
key, immediately following the 12-byte leaf or 20-byte branch slots.
Every bit pattern is a valid signed two's-complement key. The complete
validity predicate can therefore be expressed with fixed coordinates,
without repeatedly constructing key, row and child descriptors.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Binding and exact outer envelope checked, inner header admitted, inline BIGINT | Require exact body extent `24 + N * (S + 8)`, where S is the checked slot width. Verify each slot declares its exact key offset and length 8, both leaf and branch satisfy their role-specific target predicate, and adjacent signed keys increase strictly. | If the complete predicate succeeds, lend the same immutable checked view. |
| Exact fixed-width leaf geometry, native little-endian ARM64 and at least five entries | Check the first key and slot with scalar coordinates. Read only complete four-slot groups through byte loads and shuffle canonical little-endian fields into lanes. Compare offset/length, nonzero row identities and signed adjacent keys, including the preceding group. Finish the short tail in encounter order with scalar checks. | Same all-valid predicate as the scalar fixed-coordinate validator. |
| Exact fixed-width branch or shorter leaf | Use the role-specific scalar fixed-coordinate predicate. | The measured two-slot branch gather had higher cost on wide admitted nodes; the scalar route retains the checked geometry. |
| Fixed-width admission or any lane predicate fails | Resume the original checked node traversal from its beginning. | Original slot, target, key, key-order or trailing-byte diagnostic at its original precedence. No reader callback or publication was reached by the failed proof. |
| Another key type or external representation | Use the original checked traversal. | Existing typed order, reader calls and errors. |
| Already checked BIGINT view and encoded probe of exactly eight bytes | Search signed keys directly by fixed key position. Preserve leaf equality and branch lower-fence rules. | Same located slot or absence; no revalidation or allocation. |

The native lane predicate requires nonzero row IDs without narrowing.
Each branch child ID is nonzero, bounded by the maximum page ID and
distinct from the parent ID, and its birth is positive and at most
the containing page birth. At the first key the comparison prefix is
empty, so the entire signed domain including its minimum is admitted.
Subsequent lanes compare strictly against the previous signed key,
including across group and scalar tail boundaries. Fixed byte loads are
unaligned-safe and remain within the checked slots and complete key span.
The branch and leaf layouts differ only in their slot target predicate.
No view of unchecked bytes is exposed, and the persisted bytes, checksums
and snapshot authority are unchanged.

For N entries, both validators take O(N) time, constant auxiliary space
and no additional I/O or allocation. A declined proof followed by the
ordinary validation takes at most two bounded node traversals, preserving
the original first failure even when two slots are malformed. N is
bounded by the payload capacity (814 leaf or 582 branch entries). The
checked binary search takes O(log N) comparisons using direct fixed
positions. Native and scalar predicates require differential fixtures at
short, full and partial group boundaries, negative and maximum keys,
malformed offsets and widths, invalid coordinates, duplicates, inversions
and competing faults. Qualification compares the kernel and native
end-to-end indexed reads and mutations separately against the prior source.

## Full-width TEXT

The admitted TEXT domain extends from the inline bound of 4,054 bytes to
the SQL text limit of 1,048,576 bytes. The encoding of every all-inline node is
preserved. Nodes carrying an external key use representation version 2
at offset 20 and the schema's zero-based primary column ordinal as an
unsigned 16-bit value at offset 22. Version 2 applies to TEXT and requires
at least one external slot. Both versions use the same binary collation.

An inline slot retains its original length and contents. An external slot
uses the length sentinel 65,535 and consumes exactly 28 packed bytes at its
key offset. It stores a little-endian 32-bit logical length, a little-endian
64-bit stable row identity, and a little-endian page reference as 64-bit ID
and 64-bit birth. Its length must exceed the inline limit and its row
identity must be nonzero. A leaf repeats its own indexed row identity. A
branch records the source row identity of its lower fence. The external
page ID must differ from the containing index node and any associated child.
Its birth may be at most the containing node's birth.

The external reference points to the same checked overflow index as the
row's large TEXT primary column. The owner is the index's table, the
external key's row identity and logical length, and the bound primary
column ordinal. Multiple fences can reuse this owner. An encoder borrows
the complete SQL key and checks its order regardless of where its bytes
will be stored. Caller-owned stage verification must authenticate the
row value, the index occurrence and every external reference against that
same snapshot before relying on or publishing the prepared graph. A
retained lower fence keeps its external reference alive across changes to
the logical row owner until the fence is replaced or retired.

Decoding advances through `{Envelope, LocalShape, Ordered, Rejected}`.
The checked view accepts the external extent, owner shape and coherent
version. To enter `Ordered` it compares every adjacent key in the supplied
snapshot. A stored external comparison opens the checked overflow index,
reads and checks chunks in ordinal order, and stops at the first differing
unsigned byte or when a logical length decides the comparison. Two equal
owner descriptors with the same physical incarnation can compare equal
directly. A point lookup then uses the same comparator for branch
partitioning, key equality and both edge fences. Comparing a borrowed SQL
probe neither copies it nor allocates a complete decoded stored key. A
detected I/O or corruption failure returns a rejected result and no
absence or match. An untouched chunk remains outside a comparison's
witness. Whole-graph verification consumes external keys in full.

A maximum-length key occupies at most 65 data chunks in one overflow index.
One comparison borrows up to two fixed-size overflow index images and
two fixed-size chunk images. A traversal retains the current index page,
bounded inline fence storage and external descriptors. Assuming a reader
call returns, each comparison reads at most two overflow indexes and
130 chunks. An owning key decode explicitly allocates at most the SQL
TEXT limit and reports allocation failure as `limit` with optional diagnostic
text. The reader and its immutable
snapshot outlive any comparison using them. Retrying, reclamation and
publication remain the responsibility of the caller.
