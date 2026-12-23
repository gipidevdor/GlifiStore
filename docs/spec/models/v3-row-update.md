# V3 row replacement planning [I]

- Requirement `GFS-FINAL-PAGED-HTAP-001`
- Authority [ADR 0024](../../adr/0024-final-paged-htap.md) · [Storage v3](../storage-v3.md) · [V3 row roles](v3-row-pages.md)
- Implementation [planner](../../../src/storage/paged/row_update.cpp) · [native witness](../../../tests/paged_row_update_tests.cpp)

## Owners and mode

`Q = {Input, Descending, Witnessed, Copying, Prepared, Rejected}` and
`Q0 = {Input}`. The mode replaces the typed bytes of one row-backed entry
without changing its stable RowId, schema or indexed key. The calling writer
supplies the admitted base anchor, table ID, schema version, directory root,
expected row version and a canonical replacement record. It retains the
latest base owner and checked page reader throughout the call. The typed
record and any overflow references have already been checked and prepared
for this row's proposed new location by that writer.

For a segment-backed entry the composing writer can supply its checked
segment identifier and ordinal. That writer must bind the old segment,
row identity, schema and typed values under the same base anchor, including
the unchanged indexed key. The row planner checks the exact segment
location in the authoritative directory before using the witness. The new
location is a row page in either mode.

The writer reserves distinct new tail addresses from a single allocation
plan. The supplied references are in increasing physical ID order and all
have birth equal to the successor of the base generation. The first is for
the new row. The others correspond to the old directory path in root to
leaf order. A checked root of height `h` requires exactly `h + 2` total
destinations. An address above the base high water cannot overwrite any
incarnation in the retained base. The writer accounts for all other frames,
allocation closure and the target high water separately.

## Transitions

| From | Guard and action |
| --- | --- |
| Input | Reject an invalid anchor, owner, row identity, expected version, record shape or provided destination. Reject generation and record extent exhaustion with `limit`. |
| Descending | Read and validate each directory node, using its decreasing height, exact lower and inherited exclusive upper fences. Hold a private copy for its corresponding after-image. Admit only base-scoped physical references. |
| Descending | Resolve the requested entry and require its expected version. Missing rows, tombstones and stale versions return `conflict`. With a supplied segment witness, require the exact matching segment identifier and ordinal or return `conflict`. Otherwise check the stored physical row page, slot, table, schema, stable RowId and version. A segment-backed location without a witness returns `unsupported`. |
| Witnessed | Encode one new row page containing the same RowId and successor version at slot one. In the new leaf replace just that directory entry with its new typed placement. |
| Copying | Walk from leaf to root. Re-encode every old branch at its reserved new address with only the routed child's reference changed. Preserve all separators, heights, sibling references and entries off the changed row. |
| Prepared | Return the owned images in destination order, fresh directory root, previous and replacement witnesses, and exact old directory refs replaced along the path. |
| Rejected | Discard all private images and return the checked error. Corrupt stored links return `corruption` and read failures propagate. An allocation failure returns `limit` with an empty diagnostic. |

## Invariants and refinement

The planner makes no durable changes and issues no publication permission.
The source directory and row images remain unmodified. An old row page may
still contain records reachable from other entries after replacement. Its
old witness therefore supplies a possible reachability check for a later
retirement plan. Displaced directory pages also require graph and reader
drain witnesses before retirement or reuse.

Once the entire checked directory path has been captured, sort its physical
IDs in bounded scratch. Copied row locations must reference content pages
outside that path. An ancestor may retain a path reference only for the
exact routed edge being replaced. Other child aliases to path IDs are
corruption and discard the private plan. This check compares physical IDs,
including aliases with a different birth. Exhausted diagnostic allocation
keeps the selected corruption outcome. The check adds no page read. Sorting
`H` path IDs costs `O(H log H)` with bounded scratch and each copied link
uses `O(log H)` membership work. Witness a row location alias and a
non-routed branch alias while accepting ordinary shared row pages.

With one checked read per old directory node and up to one old row-page
read, the planner consumes at most 34 reads and produces at most 34
complete images. Checked segment input adds no page read inside the planner.
Scratch and role-entry storage are bounded by the fixed page size. Assuming
the admitted reader returns, traversal follows the bounded path and
terminates. The calling writer retains the previous owner on failure and
must recheck the expected latest root under its serialization authority
before publishing changes to the SQL-visible descriptor and catalog.

The native witness verifies a two-level replacement with changed-width typed
bytes, exact old images and untouched branches, shared old records, stale
versions, insufficient or unsafe placements and read failure. It composes
the after-images with the [name tree revision](paged-catalog-row-revision.md)
and publishes the resulting root set through the file owner. After reopen,
both old and new typed records resolve. Live SQL admission and retirement
still require their corresponding composed transition witnesses.
The segment case compares the exact old location, successor row page and
unchanged sibling slot, with explicit stale location and version checks
before the native reader can request any old record page.

A row-backed two-BIGINT pair replacement may compose the same checked row
planner with the [independently checked pair-index edit union](v3-pair-publication-witness.md).
The row planner still replaces only the selected stable RowId, version and
record coordinates. A key change requires both original and distinct new
pair mappings to settle in private before the catalog publishes both roots.
