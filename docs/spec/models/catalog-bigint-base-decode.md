# Typed BIGINT base-column decoding

- Requirements: GFS-STORAGE-001 and GFS-MODEL-001
- Authorities: [catalog codec bounds](catalog-codec-bounds.md) and
  [canonical primary-key validation](catalog-ordered-bigint-keys.md)

This refinement applies during private decoding of an ordinary catalog. Its
states are `Column`, `Read`, `Admit`, `Next` and `Rejected`, with `Column`
as the initial state. The immutable input, checked cursor, validated schema,
reserved column, borrowed key prefix and bounds remain with the decoder.

| State and guard | Transition and outcome |
| --- | --- |
| `Column`, checked nonnullable BIGINT schema | Select the typed reader and direct construction for the current column. |
| `Column`, any other schema | Select the ordinary cell reader and schema validation. |
| `Read`, BIGINT tag and full payload | Read the eight-byte little-endian payload and construct the signed value in the reserved slot. All bit patterns are valid for this admitted column. |
| `Read`, mismatched tag or incomplete payload | Use the ordinary checked value reader and column check at the original cursor. Preserve their first diagnostic. |
| `Admit`, completed cell | Check the current primary key where applicable, then include the cell in the existing bounds. Continue in column and row order. |
| `Next`, completed column | Record any existing ordered-key proof and move to the next column or delta. |
| Any state, error | Discard the private catalog under the existing error contract. |

The mode is selected once per column. Both modes visit the same cells in the
same order and preserve the original key comparison and bounds update order.
The reserve retains cell addresses while a key replay borrows them. Neither a
failed typed read nor a later column can outrank an earlier key rejection.
The catalog owner, storage codec and wire representation stay identical.

Let `C` be the number of columns and `N` the number of cells. Shape checks
take `O(C)` time. The typed portion reads and constructs each admitted cell
once, with `O(N)` time and no additional cell buffers, retained cells or I/O.
An unsupported schema adds one constant-time admission check per column.
A malformed typed cell adds a single bounded tag and extent check before
the ordinary checked decode. Key inversion and replay retain the established
complete-table bounds of the canonical key model.

Verify canonical re-encoding, value and bound parity, keys crossing the base
and delta boundary and a duplicate before a later malformed cell. Compare
short and large same-payload warm decodes against the same prior source.
