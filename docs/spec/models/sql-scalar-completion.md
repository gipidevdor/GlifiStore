# Fixed-offset time, intervals and bounded decimal operations

- Status [I] implemented after prior review
- Requirements GFS-SQL-001, GFS-SCALAR-001, GFS-STORAGE-001
- Authorities [bounded scalar types](sql-scalar-types.md) and [operational models](../operational-model-v1.md)

The [temporal operations model](temporal-operations.md) extends the default
precision and coordinate semantics below.

This model extends the `Unbound`, `Typed`, `Evaluating`, `Admitted` and
`Rejected` states of bounded scalar evaluation. In each mode an error
returns through the existing statement boundary before publishing writes.
NULL propagates through the new operations. Existing lookup, ordering,
transaction and snapshot lifetimes apply.

| State and guard | Transition and outcome |
| --- | --- |
| Unbound, TIME or TIMESTAMP column with optional zone clause | Bind bare and WITHOUT TIME ZONE to civil types. Bind WITH TIME ZONE to distinct UTC-normalized types. Default to microsecond precision. |
| Unbound, TIME or TIMESTAMP followed by a quoted value | Check hours 00–23, minutes and seconds 00–59 and one to six fractional digits when present. TIMESTAMP also checks the Gregorian date and the space separator. A suffix of the form ±HH:MM selects the zoned type. The offset is in whole minutes between −14:00 and +14:00. |
| Typed, valid zoned literal | Subtract the offset. Reduce UTC clock times modulo one day. Check normalized UTC timestamps against years 0001–9999. The resulting signed integer coordinate is the complete identity. Format at +00:00. |
| Unbound, INTERVAL column or literal | Bind each qualifier to its year-month or day-time family. Accept one optional leading sign on literals, inside or outside the string. Check subordinate fields at each radix, seconds at microsecond precision and the final unsigned magnitude at INT64_MAX. |
| Typed, temporal or interval comparison, key, grouping or assignment | Match the exact family and order by its integer coordinate. TIME uses civil microseconds after midnight, the zoned time and timestamp use normalized coordinates, year-month uses signed total months and day-time uses signed total microseconds. The two interval families use signed bounds from −INT64_MAX to INT64_MAX. |
| Typed, DECIMAL multiplication | Form the exact signed product. Start with the sum of operand scales. If it exceeds eighteen, round once at scale eighteen. Remove redundant trailing fractional zeros only as needed to fit the 18-digit coefficient. Reject an unrepresentable result. |
| Typed, DECIMAL division | Require a nonzero divisor and evaluate at scale max(6, left scale, right scale). Round the exact quotient once. Reject an unrepresentable coefficient. |
| Typed, ROUND(decimal[, scale]) | Use scale zero by default. Accept a BIGINT scale in 0–18. Preserve exact digits when padding, check the 18-digit coefficient and round once when dropping places. |
| Evaluating, a decimal operation discards fractional digits | Choose the nearest value at the target scale, with ties away from zero. Use bounded integer arithmetic. Explicit DECIMAL casts and assignment retain the original exact scaling rule. |
| Admitted, encode or decode | Extend existing type maps by the codes in [ADR 0035](../../adr/0035-sql-time-and-interval-encodings.md). Reject invalid frame sizes, schema attributes or scalar ranges before admission. |

Literal qualifiers count base-12 months, base-24 hours below days and
base-60 minutes and seconds below their parent fields. A leading field
can exceed its subordinate radix. Fractional seconds require a SECOND
end field. Both interval families format as signed values in their
maximal qualifier. DECIMAL mixed-type rules, SUM order and legacy approximate and integer
arithmetic keep their prior contracts.

Refinement requires agreement across comparison, hash and primary index
for equivalent offsets and interval spellings. Check end-of-day and
end-of-calendar normalization, malformed and boundary literals, decimal
ties and zero, rounding carry and multiplication/division overflow, exact
cast rejection and statement atomicity. Exercise typed parameters and
results through SQL, reopen, full and paged catalog encodings, offline
conversion and old-byte and malformed-payload witnesses. Integer bounds
must hold before any multiply, shift or narrowing of untrusted data.
