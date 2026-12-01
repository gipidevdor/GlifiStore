# V3 primary index [I]

- Requirement `GFS-FINAL-PAGED-HTAP-001`
- Authority [ADR 0030](../../adr/0030-v3-typed-pages-and-offline-publication.md) · [Storage v3](../storage-v3.md) · [Row identity and indexes](../final-htap-integration.md#row-identity-and-indexes)
- Implementation [codec and view](../../../src/storage/paged/primary_index.cpp) · [lookup and interfaces](../../../src/storage/paged/primary_index.hpp)

## States and guards

The control states are `Q = {Input, Encoded, Checked, Descending, Located, Absent, Rejected}`. The entry states are input to an encoder or decoder, or a requested lookup bound to a pinned snapshot. Encode, decode and point lookup are separate modes. The caller owns the input values and the snapshot throughout the call. An encoded image owns its page bytes and carries no publication authority.

- An empty index has a null root and contains no entries. Index operations receive a table identity, schema version and one SQL scalar key type. The stored node must carry the matching binding and an admitted representation version. Both versions use binary TEXT collation.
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

## Outcomes and refinement obligations

- Input shape errors, duplicate leaf keys and capacity violations return distinct invalid argument, constraint or limit outcomes. Malformed stored nodes and broken visited edges return corruption. Read failures propagate. A rejected operation supplies no image, checked view or match.
- Encode and decode use bounded slots, checked extents and explicit little-endian access. Point lookup holds one index image, bounded key fences and scratch for external comparisons. The reader must fill the image for the requested V3 reference or return an error. Replacing the scratch image invalidates all views into it. Assuming each read returns, lookup performs at most 33 index-node reads and terminates. The operation has no retry or cancellation state.
- The caller pins a consistent root and resolves a located row identity through the same snapshot's row directory. Whole-graph verification must visit all edges, establish reachability and resolve every indexed row to its matching typed value. Point lookup checks its visited path.
- [Native witnesses](../../../tests/paged_primary_index_tests.cpp) cover signed, floating-point, text and Boolean ordering, canonical bytes, duplicate admission, capacity, malformed bound nodes, branch routing, checked fence propagation and an absent result. These witnesses exercise implementation properties under bounded fixtures.

## Full-width TEXT

The admitted TEXT domain extends from the inline bound of 4,054 bytes to
the V2 limit of 1,048,576 bytes. The encoding of every all-inline node is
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

A V2-sized key occupies at most 65 data chunks in one overflow index.
One comparison borrows up to two fixed-size overflow index images and
two fixed-size chunk images. A traversal retains the current index page,
bounded inline fence storage and external descriptors. Assuming a reader
call returns, each comparison reads at most two overflow indexes and
130 chunks. An owning key decode explicitly allocates at most the V2
TEXT limit and reports allocation failure. Standard allocation in
diagnostic paths may remain exceptional. The reader and its immutable
snapshot outlive any comparison using them. Retrying, reclamation and
publication remain the responsibility of the caller.
