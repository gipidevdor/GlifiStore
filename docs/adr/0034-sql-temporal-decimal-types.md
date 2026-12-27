# ADR 0034: additive temporal and exact numeric encodings

- Status accepted
- Date 2026-12-01
- Prior model [bounded scalar types](../spec/models/sql-scalar-types.md)

## Decision

Extend the paged encodings with checked scalar codes.
Keep existing headers, descriptors, tags, offsets, transaction order and
replay rules. The signed fields below use two's-complement little endian.

| Type | V3 schema and key type | V3 cell tag | Cell payload |
| --- | ---: | ---: | --- |
| DATE | 5 | 6 | Signed 32-bit days since 1970-01-01 |
| TIMESTAMP | 6 | 7 | Signed 64-bit microseconds since 1970-01-01 on the fixed zero-offset axis |
| DECIMAL | 7 | 8 | Signed 64-bit coefficient followed by one scale byte |

Paged cell tag 5 continues to identify overflow TEXT. The existing
four-byte column attribute retains the VARCHAR byte bound for TEXT.
DECIMAL uses the low byte for scale and the next byte for precision.
The upper bytes must be zero. DATE and default TIMESTAMP attributes are zero.
[ADR 0036](0036-temporal-column-modifiers.md) defines explicit precision.
DECIMAL row values use the column's declared scale and fit its
precision. The paged DECIMAL key uses the same fixed-width payload
with trailing coefficient zeros removed as far as the scale permits.
Keys compare by scalar value and reject noncanonical encodings.

## Compatibility

V3 readers admit the checked paged type codes. Encodings of pre-existing
paged types are byte-identical. An earlier paged reader can reject an unknown
type code. Recovery still validates
the storage container before admitting its logical catalog, so file-open
compatibility across such versions follows catalog admission.
