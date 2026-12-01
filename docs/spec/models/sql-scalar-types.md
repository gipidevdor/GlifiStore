# Bounded temporal and exact numeric SQL types

- Status [I] implemented after prior review
- Requirements GFS-SQL-001, GFS-SCALAR-001, GFS-STORAGE-001
- Authorities [client semantics](../client-semantics-v1.md), [storage v2](../storage-v2.md) and [operational models](../operational-model-v1.md)

The [fixed-offset and interval model](sql-scalar-completion.md) extends this
baseline with additional scalar families and decimal operations.

The states are `Unbound`, `Typed`, `Evaluating`, `Admitted` and
`Rejected`. The current SQL statement and transaction retain their
ownership, work accounting and publication rules. The value modes are
legacy, nullable Gregorian date, nullable civil timestamp and nullable
exact decimal.

| State and guard | Transition and outcome |
| --- | --- |
| Unbound, `DATE` or `TIMESTAMP [WITHOUT TIME ZONE]` column | Admit DATE on years 0001–9999, or the same civil range at microsecond resolution. |
| Unbound, recognized temporal keyword followed by a string token | Parse `DATE 'YYYY-MM-DD'` or `TIMESTAMP 'YYYY-MM-DD HH:MM:SS[.ffffff]'`. Calendar, time and trailing input are checked. DATE and TIMESTAMP remain usable as identifiers outside these contexts. |
| Unbound, DECIMAL, DEC or NUMERIC declaration | Admit precision 1–18 and scale 0–precision with default (18,0). |
| Typed, same-type comparison, grouping, ordering or non-null COUNT | Compare exact identities under the existing NULL rules. Decimal comparison uses numeric equality across scales. |
| Typed, decimal cast | `CAST(expr AS DECIMAL(p,s))` accepts exact decimal, BIGINT, valid decimal text and NULL. Scaling is exact. Reject overflow or loss of nonzero fractional digits. |
| Typed, column assignment | Require the matching temporal type. Decimal accepts decimal and BIGINT, checks declared precision and stores at the declared scale. Apply existing constraints before installation. |
| Typed, decimal unary sign, addition, subtraction or SUM | Require DECIMAL or NULL operands. Align exactly to the greatest operand scale. Enforce the 18-digit coefficient bound. SUM uses the existing encounter order and returns NULL on empty input. |
| Typed, same-type scalar expression | Apply the operations in the current scalar models. Existing unadorned approximate literals and arithmetic retain their types. |
| Admitted, encode or decode | Use the checked scalar tags and little-endian fields in [ADR 0034](../../adr/0034-sql-temporal-decimal-types.md). Reject invalid wire widths, out-of-range values and schema disagreements before publishing. |

Civil TIMESTAMP SQL literals use a space and carry civil coordinates.
The public Timestamp stores the corresponding microseconds on the epoch
axis using a fixed zero offset. Public C++ inputs and owning results preserve the distinct
scalar types. Primary keys use the same equality and ordering as SQL.
Decimal hash and index identity ignore redundant scale zeros. The type
encoding is explicit and independent of the C++ object layout.

Refinement requires old catalog and page bytes to reproduce exactly, new
types to round trip without conversion to text or binary floating point,
constraints to reject atomically, and original snapshot owners to retain
their values. Exercise signed endpoints, duplicate keys, NULLs, decimal
overflow and exact rounding rejection, legacy golden bytes, corrupt
scalars, full reopen and offline paged row and index verification.

## Checked clock digit fields [I]

Clock and numeric offset parsing first check their existing outer extent
and separator guards. For each bounded field, the low octet of a byte minus
ASCII zero belongs to zero through nine only for an ASCII digit. A single
traversal accumulates the unsigned value and records whether every byte
passed that check. The maximum width of six bounds the accumulator even
when a byte fails. Only fields whose checks all passed reach the existing
clock range checks. DATE retains its previous validation and conversion
order after the matched native control identified a cost from using the
same single-pass loop.

An unrecognized byte keeps the same diagnostic as the original field
validation. Fraction width and separator diagnostics precede accumulation.
Calendar and clock normalization use their existing coordinates, signs and
bounds. Parsing borrows the field until the enclosing call returns and adds
no state to the scalar. The matched native Release verification compares
valid values and diagnostics after substituting every byte at every field
position. Native paired measurements exercise fixed-width dates, clocks
and timestamps with and without numeric offsets.
