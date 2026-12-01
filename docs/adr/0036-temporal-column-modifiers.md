# ADR 0036: canonical temporal and interval column modifiers

- Status accepted
- Date 2026-12-01
- Prior model [temporal operations](../spec/models/temporal-operations.md)

## Decision

Extend the existing four-byte little-endian column attribute in the V2
catalog and paged schema. Clock and interval type tags, value payloads and
primary index order continue to follow [ADR 0035](0035-sql-time-and-interval-encodings.md).

For TIME and TIMESTAMP with or without a time zone, the low byte is zero for
the default fractional seconds precision of six. Codes one through six
represent precisions zero through five. All other bytes are zero.

| Interval attribute byte | Meaning |
| ---: | --- |
| 0 | Zero selects the full qualifier of the interval family. Other values pack the first field plus one in the high nibble and the last field plus one in the low nibble. YEAR through SECOND have field ordinals zero through five. Full qualifiers use code zero. |
| 1 | Zero leaves the leading precision bounded by the coordinate domain. Codes 1–19 set the maximum number of leading digits. |
| 2 | For a SECOND end field, the fractional precision uses the same codes as time and timestamp. Otherwise this byte is zero. |
| 3 | Reserved zero. |

A descriptor rejects any field combination outside its family or any
noncanonical alias. Exact row admission checks coordinate divisibility and
the leading bound. Index keys retain canonical signed coordinates.
Equality checks used in V2 patch admission and V3 offline publication
include the resolved column modifiers.

Existing default attribute bytes retain their interpretation. Columns
with nondefault modifiers require a reader that understands this decision.
The container, type codes, publication and replay contracts are unchanged.
