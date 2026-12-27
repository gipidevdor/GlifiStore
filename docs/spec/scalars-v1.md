# Scalar values v1

The native foundation types live in `<glifistore/scalars.hpp>`. SQL rules for
binding, evaluation and catalog admission are defined in the
[scalar models](models/sql-scalar-types.md).

## Decimal

`Decimal` stores a signed 64-bit coefficient and an unsigned scale. The coefficient
magnitude is at most 999999999999999999 and scale is 0 through 18. The represented
value is coefficient times 10 to the power of negative scale. No floating-point
conversion or nonstandard wide-integer type is involved.

`parse` accepts an optional sign, one or more integer digits and an optional point
followed by one or more fractional digits. It rejects whitespace, exponents, missing
parts, coefficient overflow, scale overflow and input longer than 64 bytes. Leading
zeros do not increase the numeric coefficient. `from_parts` applies the same
coefficient/scale bounds, including for INT64_MIN inputs without signed overflow.

Formatting preserves scale, removes a redundant positive sign and leading integer
zeros, and canonicalizes negative zero. Thus `001.20` formats as `1.20`, while
`-0.000` formats as `0.000`. Equality and ordering are mathematical: `1.20 == 1.2`.
Equal scales compare the signed coefficients directly. For unequal scales, a
signed quotient and remainder compare the finer coefficient at the coarser
scale without multiplying either operand. The SQL profile defines precision
and scale propagation for its arithmetic operators and ROUND.
[Decimal evaluation](models/sql-scalar-completion.md)

## Date

`Date` is a proleptic Gregorian date in years 0001 through 9999. Its representation
is signed days since 1970-01-01. Parsing accepts exactly `YYYY-MM-DD` and validates
month lengths and Gregorian leap rules. Formatting emits the same fixed-width form.
Year zero, invalid calendar dates, additional text and out-of-range epoch offsets
are rejected. Ordering is chronological.

## Timestamp

`Timestamp` stores signed microseconds since 1970-01-01T00:00:00Z, bounded to the
same calendar years as Date. Parsing accepts `YYYY-MM-DD HH:MM:SS` or a `T`
separator, optionally followed by one through six fractional digits and an optional
final `Z`. A missing zone is interpreted as UTC. Other time zones, leap seconds,
out-of-range time fields and fractional precision greater than six are rejected.

Formatting always emits `T` and `Z`, and six fractional digits when the microsecond
fraction is nonzero. Negative epoch offsets use floor-to-day conversion, so -1
microsecond is `1969-12-31T23:59:59.999999Z`. Ordering is chronological. No local
time-zone database or daylight-saving interpretation is performed.

## Clock times, fixed offsets and intervals

`Time` stores civil microseconds after midnight, in the half-open interval
from zero to one day. It parses and formats `HH:MM:SS[.ffffff]`.
`TimeWithZone` and `TimestampWithZone` require a signed numeric offset through
±14:00 when parsed. They store UTC clock or epoch microseconds and format
with `+00:00`. Equivalent offsets share the same ordering and hash identity.
Year limits apply to the normalized date in a zoned timestamp.

`YearMonthInterval` stores signed months and `DayTimeInterval` stores signed
microseconds. Both admit magnitudes up to INT64_MAX and format in the
full-family SQL forms. The native types admit checked integer coordinates.
SQL literals parse the qualified components before constructing a value.
[Temporal precision, arithmetic and named zones](models/temporal-operations.md)

## Verification scope

`tests/scalar_tests.cpp` exercises signs, scale-preserving roundtrips, exact mixed
scale ordering, coefficient/scale bounds, invalid syntax, date endpoints, a complete
400-year Gregorian cycle, timestamp epoch/endpoints, offset normalization
and interval coordinates. Separate SQL and wire witnesses cover expression
evaluation, assignment and persistence.
