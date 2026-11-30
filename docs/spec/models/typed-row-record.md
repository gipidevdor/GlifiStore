# Typed inline row records

- Status [I] implemented after prior review and native verification
- Requirements GFS-RECORD-PAGES-001 and storage phase 02 of the [roadmap](../../roadmap.md)
- Authorities [row-record page](row-record-page.md), [catalog codec](catalog-codec-bounds.md), [operational model](../operational-model-v1.md)
- Implementation `src/catalog/row_record_codec.hpp`, `src/catalog/catalog_codec.cpp`
- Witnesses `tests/catalog_tests.cpp`, `tests/index_branch_tests.cpp`

## State, data and modes

The encoder borrows positional schema and values for a synchronous call. The
decoder borrows the same schema and one exact record extent, including bytes
borrowed from a checked page slot. Output storage belongs to the returned
byte vector or `Row`. A decoded TEXT owns its bytes and survives page changes
or page destruction. Mutating or destroying borrowed inputs during either
call violates the caller's lifetime contract.

Use `M=(Q,D,Σ,→,Q0,Inv,Out)` with `Q={Input, Admitted, Counting, Emitting,
Reading, Ready, Rejected}` and `Q0={Input}`. Data includes the positional
columns, immutable input, row extent or encoder byte allowance, and private
cursor, count and output. Encode and decode are independent modes. A caller
supplies one to 10,000 supported positional column types. Primary-key column
flags require a non-nullable value. A TEXT length bound applies only to a TEXT
column. Names and cross-row primary-key uniqueness are properties of the
catalog authority. The schema and column order are fixed for a single call.

Each record concatenates the same tagged, explicitly little-endian cells as
one `GSCAT001` delta row, in positional column order. The existing catalog
cell reader, writer and schema checks are the authority for tags, integer
and DOUBLE payloads, TEXT length and bytes, canonical BOOLEAN and NULL. A
record slot supplies its extent and the caller supplies its schema. There is
no separate prefix or persisted C++ object layout. The codec extent ceiling
is 32 KiB. Page geometry, slot overhead and aggregate page capacity remain
guarded by the row-record page component.

| Transition | Guard, action and outcome |
| --- | --- |
| `Input → Admitted` | Validate positional schema bounds and supported column definitions. For encode also check value count and that the supplied capacity is at most 32 KiB. Shape failures give `invalid_argument`, with no ownership transfer. |
| `Admitted → Counting` | For encode, validate each value under the same type, NULL, finite DOUBLE and TEXT limits as the catalog. Compute the exact extent with the existing counting writer. Incompatible cells retain catalog corruption diagnostics. A row exceeding the supplied capacity gives `limit` before allocating record bytes. |
| `Counting → Emitting → Ready` | Reserve the admitted extent, emit the same cells and return one owned vector. No caller-visible mutation occurs. |
| `Admitted → Reading` | For decode, reject an extent outside the hard ceiling or below the schema's minimum row size with `corruption` before allocating the row. Read one value for each positional column through the existing catalog reader and apply the same cell constraints. Reject malformed or truncated values with the existing corruption diagnostics. |
| `Reading → Ready` | Require exact consumption of the record extent and return one owning `Row`. Extra bytes give `corruption`. |
| `Emitting` or `Reading` → `Rejected` | Allocation failure gives `limit`. Discard private output. Diagnostic allocation follows the project's ordinary resource-failure contract. |

The work and ownership are bounded by the admitted column count and byte
extent. Rejection preserves every input byte and returns no partial owner.
These operations do not allocate pages, navigate an index or publish a root.
There is no concurrency, I/O, retry, cancellation or recovery action in the
codec. A page reader may release its pin or reuse its scratch image after a
successful decode. Existing catalog and WAL encodings remain authoritative.

## Refinement witnesses

Compare golden tuple bytes byte for byte with the delta-row suffix emitted by
the complete catalog encoder. Check signed extrema, finite DOUBLE bits,
empty and embedded-zero TEXT, both BOOLEAN encodings and nullable positions.
Exercise trailing bytes, every truncated prefix of a mixed row, invalid tags
and BOOLEAN payloads, schema mismatch, nonfinite values, declared text size,
width rejection and admitted/exceeded capacity. A native indexed page witness
must read exact typed values after v2 reopen and show that the returned row
survives the slot-byte owner's lifetime. The work leaves catalog-to-page SQL
authority, transactional root publication, overflow records and page
retirement open.
