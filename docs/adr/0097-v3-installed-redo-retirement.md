# ADR 0097 — Deferred retirement of synchronized home publications

## Decision

Extend the existing optional deferred checkpoint preference to the admitted
fallback transports. Reuse the independently admitted bounded installed-redo
prefix whenever its existing allocation and placement guards hold. A publication that completes all of its required main
synchronizations may acknowledge its checked target with the existing complete
ordinary redo record or metadata intent still present. Explicit checkpoint or
the next admitted writer settles that single record's retirement and sync before
any WAL byte can be reused. Failed retirement retains its retry obligation and
cannot arm or acknowledge a new generation.

The [operational model](../spec/models/v3-installed-redo-retirement.md) describes
the exact state boundary, native synchronization assumption, failure and resource
contracts. This uses the existing on-wire records and recovery authority. Every
mode retains its required data, anchor and seal barriers, and the bounded deferred
home prefix retains its separate replay authority. There is no claim of reduced
total synchronization count when a caller immediately checkpoints. The optional
profile and physical media qualification require native evidence.
