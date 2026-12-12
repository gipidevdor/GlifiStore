# V3 catalog identity checkpoint [I]

- Requirement `GFS-FINAL-PAGED-HTAP-001`
- Authority [ADR 0030](../../adr/0030-v3-typed-pages.md) · [Stable identities](../final-htap-integration.md#row-identity-and-indexes)

## States and modes

`Q = {Observed, Bound, Reserved, Staged, Published, Rejected}`. A writer
borrows the current admitted immutable root and prepares a private replacement
root in its serialized commit. The catalog checkpoint carries both the highest
TableId ever issued and the name tree root. An empty initial database has
counter zero. Deleting a table never decreases the counter. A nullable name
root admits a catalog emptied after one or more committed allocations.

Every nonnull catalog root is an identity checkpoint. A bare name-tree
page does not bind the table counter and is rejected before visiting its
children. An initialized file with a null catalog and no table allocation
reports counter zero. See [V3 catalog admission](v3-live-catalog-preparation.md).

A positive allocation request of size `n` reserves the inclusive interval
`[high_water + 1, high_water + n]` when both endpoints fit in `u64`. Allocation
has no durable effect until a serialized writer publishes a checked new
checkpoint, whose counter equals the interval's last ID, with its updated
name tree. Known failure discards the private checkpoint and its assignments.
`n = 0` is an invalid request. Exhaustion returns `limit` before WAL arm.

## Exact body bytes

The role is `catalog` and the body is 32 bytes. Integers are explicit little
endian. The header uses the ordinary checked v3 envelope.

| Body offset | Bytes | Field |
| ---: | ---: | --- |
| 0 | 4 | ASCII `GVI3` |
| 4 | 2 | Format version `1` |
| 6 | 2 | Reserved zero |
| 8 | 8 | Highest TableId issued |
| 16 | 16 | Canonical nullable name root `PageRef` |

An admitted nonnull name root has a positive representable physical ID and
birth. Its ID differs from the containing checkpoint and storage root set.
Its incarnation is no later than its parent and fits the pinned anchor's
extent. A nonnull name root requires a positive table counter. The parent
root-set binding and the set of occupied table IDs are checked by the
publishing or full traversal caller.

## Name binding and outcomes

`Observed → Bound` checks a name through the admitted catalog tree. A create
supplies expected absence. An existing-table operation supplies its expected
stable TableId, schema version and logical revision. A different binding,
including presence or absence, yields `conflict`. A found descriptor's TableId
cannot exceed the current checkpoint's high-water witness. A write with
physical placement dependencies additionally compares the returned descriptor
with the observed layout and owner references under the same retained root.
These observations have no authority after releasing the serialized writer.

Invalid expected identity, name, reservation count or address yields
`invalid_argument`. Invalid encoded body, mismatched envelope or contradiction
in a found table's persisted issuance yields `corruption`. Checked reads
propagate their failures. A successful binding or reservation remains private.
It neither edits the committed tree nor advances any counter.

## Refinement obligations

Verify independent bytes, child incarnation and extent checks, null roots
before and after issuance, exhaustion, exact existing-table and absent-name
observations, name rebinding and counter mismatch. Integration must bind the
checkpoint to its root set, preserve all prior issued IDs through root
publication, and cover concurrent creates and logical/physical revision
changes under the live commit authority.
The [native checks](../../../tests/paged_catalog_identity_tests.cpp) cover
checkpoint bytes, issuance and name binding. The
[graph checks](../../../tests/paged_catalog_reader_tests.cpp) verify the
counter after file reopen and reject a table above it.
