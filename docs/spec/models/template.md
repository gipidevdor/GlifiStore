# Component model: <identifier and name>

- Requirement / ADR / authoritative runtime specification:
- Status: [I] implementation-derived baseline or [P] proposed contract:
- Source and test references; model revision and review evidence:

## State and modes

Instantiate `M=(Q,D,Σ,→,Q0,Inv,Out)` from the
[modelling contract](../operational-model-v1.md). Define each control state by a
data predicate. Identify transient states and externally observable boundaries.
List orthogonal modes, supported combinations and the only legal mode-change events.
State owners, borrowers, thread confinement, external resources and initial conditions.

## Guarded transitions

| From / mode | Event and guard | Action and external effects | Outcome | Successor / postcondition |
| --- | --- | --- | --- | --- |
| <state> | <call, predicate> | <mutation, synchronization, I/O> | <ok / expected error / exception> | <state and preserved/changed data> |

Cover success, checked rejection, conflicts, resource exhaustion, external failure,
cancellation, move, destruction and recovery where applicable. Mark caller
precondition violations separately; do not invent checked errors for them.

## Invariants and composition

| Invariant ID | Predicate and boundary | Assumptions | Establishment / preservation obligation |
| --- | --- | --- | --- |
| <id> | <safety predicate> | <environment/ownership/order> | <transition cases or unresolved obligation> |

Identify visibility/linearization points and relations to other component models.
Keep logical atomicity, file publication, flush acknowledgement and physical
durability distinct. State the implementation-to-model relation and its unresolved
representation, exception and memory-order obligations.

## Progress and limits

Separate safety from liveness. Define bounds, retry policy, fairness assumptions,
blocking operations and cancellation quiescence. State what is not bounded,
including aggregate ownership, scheduler delay or standard allocation when relevant.

## Verification matrix and residual obligations

| Transition / invariant | Normal / boundary / negative case | Tool and evidence | Remaining gap |
| --- | --- | --- | --- |
| <id> | <case> | <actual test/log/proof result> | <unproved or untested property> |

Do not label an obligation proved because a corresponding test passes. If model
checking is supplied, identify its bounds, abstraction, checked formulas and
fairness assumptions. If an inductive proof is supplied, identify initialization,
preservation and implementation refinement separately. Otherwise mark them open.
