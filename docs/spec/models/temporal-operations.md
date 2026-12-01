# Temporal precision, arithmetic and named zones

- Status [I] implemented after prior review
- Requirements GFS-SCALAR-001, GFS-SQL-001, GFS-STORAGE-001, GFS-DETERMINISM-001
- Authorities [scalar evaluation](sql-scalar-completion.md), [client semantics](../client-semantics-v1.md) and [operational models](../operational-model-v1.md)

The existing Unbound, Typed, Evaluating, Admitted and Rejected states
apply. Modes are exact column assignment, scalar arithmetic and explicit
named zone conversion. The statement owns its syntax tree, value slots and
any bound zone rules. The transaction retains the private candidate until
the regular validation and publication boundary. Rejection discards the
candidate and preserves earlier successful statements. Snapshot borrows end
with their existing consumer, and bound zone objects are destroyed when the
statement releases them. These modes add no retry or cancellation protocol.

| State and guard | Transition and outcome |
| --- | --- |
| Unbound, TIME or TIMESTAMP declaration with optional `(p)` | Bind fractional seconds precision 0–6, default six. Apply the same rule with and without a zone clause. |
| Unbound, INTERVAL declaration or literal | Bind any of the thirteen consecutive field qualifiers, within one family. Leading precision is optional in 1–19. A SECOND end field admits fractional precision 0–6, default six. A single SECOND takes leading precision first. |
| Typed, temporal or interval column assignment or checked interval literal | Require exact divisibility by the last unit. For fractional seconds use `10^(6-p)` microseconds. If a leading precision was declared, require the absolute coordinate divided by the first unit to be below `10^p`. A precision constraint returns a checked rejection without discarding digits. |
| Typed, interval unary sign, matching interval addition/subtraction or SUM | Produce the same family. Check the signed magnitude before narrowing and use encounter order for SUM, including the empty/NULL contract. |
| Typed, interval multiplied by BIGINT in either order or divided by BIGINT | Preserve the family. Check the magnitude before multiplying. Division rejects zero and any nonzero remainder. |
| Typed, DATE or TIMESTAMP plus or minus a year-month interval | Adjust Gregorian months on the civil or normalized UTC axis, preserving time of day and clamping a missing day to the last day of the result month. Check years 0001–9999. The original datetime type is retained. |
| Typed, datetime plus or minus a day-time interval | Add exact microseconds. DATE starts at midnight and produces civil TIMESTAMP. TIME wraps modulo one day. TIMESTAMP retains its family and checks calendar bounds. Addition also accepts the interval in the first position. |
| Typed, two datetime values of the same type subtracted | Produce the signed difference in microseconds as a day-time interval. For DATE use whole days. A clock difference uses the signed difference of the two stored coordinates. |
| Typed, valid temporal expression with NULL operand | Return NULL. An untyped NULL is compatible if some allowed operand type fits the expression. Ambiguity retains NULL typing. |
| Unbound, `timestamp AT TIME ZONE 'name'` | Require a TIMESTAMP family and load explicit, bounded rules for the named identifier. Retain the immutable rule handle through evaluation. SELECT bindings check names before traversal. INSERT binds each value in the normal encounter order before evaluating it. |
| Evaluating, civil timestamp and bound named zone | Resolve against the named rules. Exactly one instant yields a normalized TIMESTAMP WITH TIME ZONE. A gap, overlap or unsupported range rejects. |
| Evaluating, zoned timestamp and bound named zone | Apply the unique UTC offset to produce civil TIMESTAMP. Check the civil calendar result. A NULL timestamp yields NULL. |
| Admitted, encode or decode | Require canonical modifiers and exact coordinate agreement in checked catalog, row and schema roles. [ADR 0036](../../adr/0036-temporal-column-modifiers.md) |

Same-type comparison, hashing and key ordering use the existing coordinate.
The metadata qualifies table admission and assignment. It does not change
the scalar payload, result formatting or arithmetic resolution. Numeric
BIGINT, DOUBLE and DECIMAL operations retain their existing rules. Year-month
and day-time values remain separate families. Named zones use the rules
admitted from native macOS for the bound statement. File bytes contain the
normalized values, independent of any later revision to the rule database.
The name is a bounded ASCII region identifier recognized by the native
rule inventory, or UTC. Evaluation of a statement candidate binds at most
32 distinct names. If a fast path declines a private candidate, the
ordinary path binds and evaluates its own candidate before publication.
The adapter owns the selected immutable Core Foundation
zone. It reads a bounded TZif image to collect possible offsets, including
the footer offsets, and confirms each candidate using the platform's
whole-second offset lookup. The coordinate retains its fractional part.
The civil conversion may compute the floor of its coordinate in seconds
once before the candidate loop. For a whole-second offset `z`, the identity
`floor((civil - z * 1000000) / 1000000) = floor(civil / 1000000) - z`
holds for both signs of the civil coordinate. Probes retain their order,
membership check and outcomes. Only a uniquely matched offset is
subtracted from the original microsecond coordinate.
The civil conversion's work charge accounts for the number of candidate
offset probes. The semantics are reproducible for a given named rule
version. An OS rule update can alter a newly evaluated named conversion.
[Apple Core Foundation time zones](https://developer.apple.com/documentation/CoreFoundation/CFTimeZone)
[TZif format](https://www.rfc-editor.org/rfc/rfc9636.html)

Refinement requires exact legacy descriptor and scalar bytes, checked
rejection of malformed modifiers and values, and identical metadata in
sparse candidates and verified offline imports. Exercise end-of-month and
leap-year adjustments, wraparound, calendar and signed bounds, zero and
inexact division, interval SUM order, statement rollback, all precision
boundaries, DST gaps and overlaps, and concurrent query ownership. Named
rule source identity and coverage limits accompany the native results.
