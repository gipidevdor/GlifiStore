# Multiple record pages and sparse catalog commits

- Status [I] implemented after prior review and native verification
- Requirement GFS-PAGED-SPARSE-COMMIT-001
- Decision [ADR 0023](../../adr/0023-multipage-paged-commits.md)
- Composition [paged catalog](durable-paged-catalog.md), [row slots](row-record-page.md) and [same-extent commits](same-extent-page-commit.md)
- Sources `src/catalog/paged_catalog.cpp`, `src/catalog/paged_row_replacements.cpp`, `src/core/database.cpp`
- Witnesses `tests/catalog_tests.cpp`, `tests/index_branch_tests.cpp`, `tests/engine_tests.cpp` and `tests/fault_tests.cpp`

The [operational model](../operational-model-v1.md) starts in `Visible` with
the catalog snapshot, its committed generation, one serialized v2 owner and
its optional published index root. `Decoding`, `Preparing`, `Persisting` and
`Indeterminate` retain the existing catalog and WAL meaning. Within
`Preparing`, the modes are complete ordinary encoding, complete paged
encoding and sparse paged preparation. Only the existing writer can move a
prepared catalog into visibility after the WAL acknowledges it.

## Payload and admission

The opt-in schema covers one nonempty ROW table, one nonnullable BIGINT
primary key and no base. Up to 512 rows can occupy up to eight full 16 KiB
record pages. A single last-page index leaf binds one opaque point token to
each positive page and slot. The first page holds the schema and root.
Complete encoding packs slots densely in insertion order and fills each
record page until the next admitted record would not fit. Other shapes and
over-capacity inline records continue through ordinary encoding.

The three-page `GSCAT002` layout retains its exact byte rules and writer
admission for one record page with at most 256 rows. `GSCAT003` uses the same
40-byte little-endian metadata header and schema-only payload, with the new
magic and a positive record-page count at offset 36. The committed payload
contains exactly that count plus the metadata and leaf pages. The leaf root
equals the record-page count plus two, and the height remains one. The new
magic is canonical when the geometry or row bound needs it. Record pages
are nonempty. Within each page the decoded order is stable slot order. At a
page boundary the next record must exceed the previous page's free slot
capacity. All exact page/slot bindings, counts and dual generation fields
are validated before SQL publication. Old paged and ordinary layouts remain
readable. No page ID in an unchecked header can address a file read.

## Guarded transitions

| Transition | Guard, effect and outcome |
| --- | --- |
| `Decoding → Visible` | Verify exact metadata, the bounded extent, admitted schema, record pages, insertion order and index bijection. The live root belongs to that v2 generation. Return `corruption` for malformed persisted bytes or `limit` for a checked allocation failure. |
| `Visible → Preparing`, full mode | Use the existing SQL transaction dependency check and validated working state. Encode record pages and the index privately. Advance the catalog generation and place the leaf at the end of the new extent. Mode or capacity nonadmission selects ordinary encoding. |
| `Preparing → Preparing`, sparse admission | While serialized on the unchanged source generation, compare published and validated target row order, positional schema, count and each BIGINT primary value. Compare row values exactly, including DOUBLE bits. Allow at most 16 changed rows. Schema, identity, count or shape changes select complete encoding. |
| `Preparing → Preparing`, sparse images | For each changed row find the live key's exact slot using the checked committed leaf. Copy each touched record page once. Compare the slot bytes with the canonical source value and require the target row to encode to the same extent. Replace the slot privately. A different extent selects complete encoding. Inconsistent live bindings, unhealthy file state or generation conflicts return an error before WAL arm. |
| `Preparing → Persisting`, sparse mode | Copy the metadata page, verify its persisted root and source generation, and advance both catalog generation fields. Submit the sorted distinct full after-images of that page and the changed record pages through the existing same-extent commit. Key order, slot extents, leaf and all other record pages retain their committed bytes. A no-op at the row level submits only metadata. |
| `Persisting → Visible` or `Indeterminate` | Publish the target catalog and root only after the existing commit acknowledges success. Definite rejection restores private metadata. An armed failure preserves poison and the existing reopen outcome. |

All planning borrows live source and target catalogs and owns temporary
bytes. No prepared bytes or record views can survive as a file-cache borrow.
The same-length replacement preserves canonical packing and makes the sparse
result equal to a complete rebuild for the admitted generations. The record
page bound limits image memory and the change cap bounds encoding work. The
plan may scan the small immutable row view, but encodes only changed rows
and reads only metadata, the index leaf and touched record pages. There is
no automatic retry, page recycling, promise of latency or new writer.

Native witnesses compare sparse plans byte for byte with full encoding.
Exercise same-page and different-page updates, missing keys, bitwise signed
zero, identity and extent fallback, two supported legacy layouts and the
new layout's extent and binding errors. SQL tests exercise root growth and
old/private visibility. The fault writer verifies exactly the metadata and
affected record frames, old state before the WAL footer and exact target
after torn application or returned partial write. General page retirement,
multi-level durable roots and lazy open remain separate work.
