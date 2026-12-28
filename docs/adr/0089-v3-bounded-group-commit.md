# ADR 0089 — Coalesce disjoint exact-hit transactions at durable publication

## Status

Accepted bounded optional refinement of V3, implemented in the public SQL
commit route with locally verified native group, fault and allocation cases.
The ordinary profile remains the default. Native equivalence, performance
and durability qualification govern any later default change.

## Decision

Use the existing serialized writer and immutable root publication to
coalesce a bounded group of overlapping, independently prepared, disjoint
exact-hit fixed-width row replacements. The leader validates actual
predecessor ownership and each row's dependency, copies the union of no
more than 64 stable keys into one private catalog plan, and acknowledges all
members only after one ordinary durable file commit. Any incompatible
request set delegates to ordered independent commits. No intermediate
physical generation is publicly visible between overlapping group members.
The [operational model](../spec/models/v3-bounded-group-commit.md) specifies
admission, timing, lifetime, outcomes, allocation bounds and recovery
obligations. The ordinary non-grouped contract and formats remain in place.

This limits the initial group profile to the existing exact-hit dependency
proof. Broader transactional observations and arbitrary group composition
require an independently qualified refinement. The mode amortizes complete
path-copy and synchronization effort without relying on concurrent mutation
of an owner or WAL-backed reads before installation.

For a captured group on the exact current predecessor, extend the existing
bounded single-writer private planning window to the checked union. Require
each member's complete observed-table set, native owner and immutable
checkpoint qualification. Under the writer, try the checkpoint mutex once and require an ordinary
cache hit shared by every member. A miss or contention delegates to gated
planning. Release this mutex before any file gate acquisition or I/O.
Use no mutable reader cache during private planning.
The writer mutex stabilizes the exact root through private positional work.
Acquire the ordinary exclusive file gate before publication preparation.
All unqualified groups keep the existing gated admission, rebase and decline
rules. The borrowed requests remain live until normal acknowledgement.
This changes no SQL serialization point or physical transfer guard.

## Volatile scheduling observations

Adopt the [generation receipt](../spec/models/v3-bounded-group-commit.md#scheduling-of-acknowledged-sql-generations-i)
under the existing measurement option. The queue assigns one capture
identifier under its mutex. The writer attaches the schedule to the actual
generation and copies the receipt before the next publication. Delegating
a union keeps the original capture on each successful independent write.
An application aggregates shared planning once per capture and storage
once per generation within one owner lifetime. Observation exhaustion
drops correlation only. Failure and recovery retain the existing protocol.

Adding the schedule and forced retirement duration changes the C++ value
layout. Rebuild consumers together with the library. Durable bytes and
acknowledgement ordering retain their existing contract. Native verification
of correlation, disabled cost and latency remains open.
