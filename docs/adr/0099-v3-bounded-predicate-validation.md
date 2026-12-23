# ADR 0099 — Bounded primary predicate validation

Status: Implemented and locally measured for the admitted primary-predicate profile.

The bounded sparse UPDATE planner already enumerates the complete signed
primary-key interval and evaluates matching rows in original encounter order.
Retain its successful work ceiling and absent keys so the existing row-version
validation can detect phantoms without a full table conflict on unrelated
changes. A point followed by other successful unchanged-key UPDATEs can use
the same absence witness. Publication continues through the single V3 writer
and existing private sparse plan. Admission remains bounded across the
complete transaction and group. The [operational model](../spec/models/v3-bounded-predicate-validation.md)
defines the states, work, visibility, failure and resource obligations.
