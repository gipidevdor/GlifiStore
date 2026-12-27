# ADR 0004: Specify operational states and modes before behavioural changes

- Status: accepted process and specification baseline; formal proof remains open
- Date: 2026-11-29
- Authority: maintainer request for academically rigorous, prior component models
- Requirements: GFS-MODEL-001, GFS-VERIFY-001, GFS-ASSURE-001

## Decision

Use the [operational modelling contract](../spec/operational-model-v1.md) for each
component. Separate finite control state, data state, orthogonal configuration
modes, guarded transitions, observable outcomes and invariants. Specify ordinary
rejection, exceptional paths, precondition violations and indeterminate persistence
separately. State safety and liveness assumptions explicitly.

The detailed baseline is reconstructed from the current engine/concurrency,
storage/foundation and frontend/tooling sources. It is descriptive evidence from
review, not retrospective proof of a priori development or correct implementation.
Future behavioural changes must update and review the relevant model before
implementation; a new component must have a model before introducing runtime code.

Require a traceable refinement argument and focused transition tests. For changed
persistence, commit, snapshot or recovery behaviour, the existing ADR requirement
continues to apply. A state table does not replace ownership/memory-order review,
SQL semantic validation, crash/fault testing or independent verification.

## Rationale and alternatives

Prose-only feature lists omit illegal transitions and error postconditions.
Unstructured state enums alone omit data predicates, environmental assumptions
and externally visible effects. A single exhaustive product automaton would hide
independent modes and is not feasible for the current unbounded ownership and
scheduler state. Compositional guarded models retain reviewable local contracts
and explicit cross-component obligations.

Executable model checking and theorem proving remain possible later steps for
specific bounded algorithms. They must identify the abstraction, explored bounds,
fairness assumptions, checked properties and implementation correspondence before
any proof claim. No tool qualification or universal correctness follows from this ADR.

## Compatibility and verification

This change specifies modelling/review obligations and documents existing behaviour.
It changes no `.gsdb` format, commit ordering, SQL acceptance, public API or runtime
algorithm. Proposed subsystems are labelled separately and remain unimplemented.

Review models against source and existing transition tests, resolve contradictions
with the authoritative runtime specifications, and record residual gaps in the
project record. All full-product and assurance gates remain open.
