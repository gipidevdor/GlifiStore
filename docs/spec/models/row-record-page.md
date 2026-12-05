# Slotted row-record page

- Status [I] implemented after prior model review
- Requirements GFS-PAGER-001 and storage phase 02 of the [roadmap](../../roadmap.md)
- Environment [Foundation pager](../pager-foundation.md) and [operational model](../operational-model-v1.md)
- Sources [row-record page operations](../../../src/storage/record/row_record_page.cpp) and [native tests](../../../tests/row_record_tests.cpp)

Row-record pages carry opaque encoded record bytes. The component governs the
layout and stability of slots within a page. It leaves record schemas, row
codecs and address publication to its caller. The SQL catalog and v2 WAL remain
the database authority.

## States and ownership

The caller owns a complete page buffer. The admitted extents are 4, 8, 16 and
32 KiB. A checked view borrows that buffer from the caller or from a retained
page pin. Its records remain readable while the buffer is alive and unchanged.
Writes require exclusive page access. Retaining or reading a view across a
write is a caller precondition violation. Each incoming record must be nonempty
and disjoint from the writable page. The mutation checks both guards.

The initial state `Unverified` admits any supplied bytes at an extent. Opening
validates the entire page and enters `Checked` on success. Initialization
validates the extent and establishes an empty `Checked` representation.
Mutation enters `Planning` for validation and arithmetic. A plan with an
admitted output enters `Applying`, which consists of nonthrowing bounded byte
operations. Rejection preserves the input state and every byte. The caller
never observes a partly applied page through this component.

A checked view can ask whether a nonempty record of a given length would
fit the current free range with one additional slot. The query uses the
same capacity condition as insertion and retains `Checked`. Its result
applies only while the borrowed image remains unchanged.

## Stable representation

| Offset | Width | Field |
| --- | ---: | --- |
| 0 | 4 | ASCII `GSR1` |
| 4 | 2 | Little-endian number of slots issued, including tombstones |
| 6 | 2 | Little-endian first byte of the packed payload suffix |
| 8 | 4 per slot | Little-endian offset and length, each two bytes |
| After slots | Variable | Zero-filled free range before the payload suffix |
| Packed suffix | Variable | Adjacent nonempty record bytes in descending live-slot order |

Slot ids start at one. The directory includes every previously issued slot.
A slot with zero offset and zero length is a tombstone. Every other slot
begins at the current packed cursor when visited in descending ordinal order
and has a nonzero length that fits within the remaining extent. The final
cursor equals the page extent, even if every record was erased. All offsets
and declared lengths fit in 16 bits. The issued slot count consumes at most
the available directory extent minus one byte, because issuing the last slot
required room for at least one record byte.

Live slots survive insert, replace, erase of another slot and the movement of
payload bytes. Erase releases the payload and retains the slot tombstone for
the entire lifetime of this page image and its successor mutations. Insert
assigns the next ordinal and never reissues a tombstone. This intentionally
bounds the number of insertions into one page lifetime. A future page owner
can retire a page or relocate live records and update references coherently.
Calling initialization for a fresh page image requires that prior references
are already retired. A bare `(PageId, slot)` is valid only within an admitted
page lifetime. File reuse, generation tagging and index reference encoding
belong to the enclosing authority.

## Guarded transitions

| State and event | Guard, result and next state |
| --- | --- |
| `Unverified`, open | Reject unsupported extent with `invalid_argument`. Reject incorrect magic, invalid directory or suffix extent, malformed slots or nonzero free bytes with `corruption`. Success returns a checked view and leaves bytes unchanged. |
| `Unverified`, initialize | Admit the extent, clear bytes and establish empty directory and suffix. Invalid geometry preserves bytes and returns `invalid_argument`. |
| `Checked`, lookup | Return an optional immutable subspan using one slot. Zero, out-of-range and tombstoned slots give absence. |
| `Planning`, insert | Validate the page and record input. Require room for a new slot and its payload in the current free range. If capacity is inadequate return `limit`. Otherwise prepend the record to the packed suffix, append a slot and return its issued id. Existing offsets and bytes stay in place. |
| `Planning`, replace | Validate the page and record input. A missing slot gives `ok(false)`. Require space for any net growth before moving bytes. More than the available free range gives `limit`. Shift only the higher-ordinal payload prefix before the record and update corresponding live offsets. Keep the same slot and return `ok(true)`. |
| `Planning`, erase | Validate the page. Missing slot gives `ok(false)`. Shift only the higher-ordinal payload prefix to reclaim the record extent, clear the newly free range and mark the slot dead. Return `ok(true)`. |

An empty or aliased record input returns `invalid_argument`. Every arithmetic
operation follows checked extents or is derived from admitted geometry and
validated directory coordinates. A successful mutation is canonical from slot
history and record bytes. The free range contains zeroes after successful
initialization or compaction. Validation and mutation perform linear work
bounded by the page extent. After validation an insert writes one record and
fixed-width metadata. Lookup is constant time after validation. No
operation allocates record storage, performs I/O, blocks or owns a file.
Diagnostic strings can allocate before Applying. Cancellation, retries and
persistence outcomes are confined to the caller. Byte-level atomicity against
interruption and durability across writes are outside this model.

## Refinement and evidence

### Private sequential page construction

A builder starts only by initializing a freshly owned page. It borrows that
fixed live span exclusively until it is destroyed or moved. Each successful
append owns the next two checked coordinates, issued slots and payload start.
It uses the same nonempty, disjoint source and capacity checks as ordinary
insertion. A rejected record preserves the coordinates and every page byte.
The move transfers access and leaves the source inactive. The caller ends
the builder before moving or exposing its page storage. This mode does not
admit externally supplied contents, replacement or erasure.

Every append preserves the checked geometry, zero free bytes and original
slot order. Earlier output was produced by the same builder and no other
writer has access, so rescanning it before the next append contributes no
new check. With `P` page bytes, `R` appended records and `B` emitted record
bytes, construction takes `O(P + R + B)` time and constant scratch, with
no I/O. The ordinary route bounds each validation separately for external
or independently mutated page images. The catalog ends the old builder
before growing its vector and creates the next builder only for a fresh
page. A record-capacity failure can carry the already validated record into
that new page in the same encounter position. Compare exact canonical bytes,
slot ordinals, alias and capacity failures against ordinary insertion on
all four page sizes. Measure complete paged catalog encoding independently
from commit and filesystem scheduling.

### Validation of borrowed images

Once the slot directory and packed record suffix are admitted, validation
checks exactly the intervening free extent with the shared storage
zero-padding adapter. The selected backend may reduce full vector groups
before testing their accumulated value. Each in-range byte contributes to
the result, short tails stay within the free extent, and empty ranges
succeed. Any nonzero byte returns the existing corruption outcome. This
check does not inspect record bytes or start a mutation.

Native checks cover exact byte goldens, malformed directory and packing,
1,200 deterministic insert/replace/erase operations with an independent
ordinal oracle, all four page sizes, capacity exhaustion, full-page alias
rejections and all-tombstone directories. An isolated Foundation pager and
buffer pool flush, close and reopen while preserving live records and dead
slots. Record SQL ownership, transactional page relocation, oversize values
and physical power-loss durability remain open.
