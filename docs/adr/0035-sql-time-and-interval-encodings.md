# ADR 0035: checked time and interval encodings

- Status accepted
- Date 2026-12-01
- Prior model [fixed-offset time, intervals and bounded decimal operations](../spec/models/sql-scalar-completion.md)

## Decision

Extend the scalar maps from [ADR 0034](0034-sql-temporal-decimal-types.md).
Cells and primary keys use a fixed eight-byte signed little-endian
coordinate. All five types use zero column attributes for their default
modifiers. [ADR 0036](0036-temporal-column-modifiers.md) defines the other
admitted attributes.

| Type | V2 schema code | V2 cell tag | Paged schema and key type | Paged cell tag | Coordinate |
| --- | ---: | ---: | ---: | ---: | --- |
| TIME | 7 | 8 | 8 | 9 | Civil microseconds after midnight |
| TIME WITH TIME ZONE | 8 | 9 | 9 | 10 | UTC microseconds after midnight, reduced modulo a day |
| TIMESTAMP WITH TIME ZONE | 9 | 10 | 10 | 11 | UTC microseconds since 1970-01-01 |
| INTERVAL YEAR TO MONTH | 10 | 11 | 11 | 12 | Signed total months |
| INTERVAL DAY TO SECOND | 11 | 12 | 12 | 13 | Signed total microseconds |

Clock coordinates are in the half-open interval from zero to one day.
Zoned timestamp coordinates share the range of civil TIMESTAMP.
Interval coordinates admit magnitudes through INT64_MAX. Compare keys
using decoded signed coordinates and check bounds before admission.

Existing scalar bytes and publication contracts retain their meanings.
New readers accept old catalogs and pages. Older readers reject new
type codes when they admit the catalog or paged role.
