# ADR NNNN: Decision title

- Status: proposed
- Date: YYYY-MM-DD
- Requirements and hazards: link the affected IDs in `engineering/project.json`.
- Supersedes or amends: link earlier decisions, or state that none apply.

## Context

Describe the concrete problem, current behavior, constraints and boundaries. Link
the normative specifications and explain why a decision is needed.

## Options considered

Describe viable options and their correctness, resource, portability and complexity
tradeoffs. State which evidence exists and what remains hypothetical.

## Decision

State the selected approach and its invariants. Identify catalog, transaction and
persistence authority, ownership and lifetime implications where affected.

## Compatibility and failure behavior

Describe API, SQL and file-format impact, versioning, migration or explicit rejection.
For persistence changes, cover commit outcomes, snapshot visibility, recovery and
ambiguous I/O results. State whether rollback or deployment reversal is possible.

## Verification and traceability

Link normal, boundary, negative and regression tests, the exact verification scope
and retained evidence. Identify updates required in specifications and the project
record. A proposed test or successful metadata check is not runtime evidence.

## Consequences and residual risks

State benefits, costs, limitations, unresolved questions and follow-up acceptance
criteria. Do not close assurance gates without the required evidence.
