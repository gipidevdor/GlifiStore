# Indexed BIGINT row pages in one v2 snapshot

- Status [I] implemented following prior review and focused native verification
- Requirement GFS-PAGED-BIGINT-ROWS-001
- Decision [ADR 0021](../../adr/0021-typed-paged-row-components.md)
- Composition [Typed row codec](typed-row-record.md), [row slots](row-record-page.md), [tree insertion](index-insert-planning.md) and [v2 page batches](same-extent-page-commit.md)
- Scope private Engine composition for one BIGINT primary key, one full row-record page per insertion and one existing point index
- Sources [Engine composition](../../../src/catalog/paged_rows.cpp) and [native verification](../../../tests/index_branch_tests.cpp)

The caller owns a healthy, externally serialized `SnapshotFile`, its working
schema and a `PagedRowTree` descriptor with a one-based index root, exact tree
height and expected v2 generation. The schema identifies one non-nullable
BIGINT primary key. The remaining columns come from the same schema used to
encode the stored row. Inputs are borrowed for a synchronous call. A returned
row owns its values and TEXT bytes. A prepared insertion owns its full page
images and intended successor descriptor. Neither result owns the file or
borrows a page from it.

The data states follow `M = (Q,D,Σ,→,Q0,Inv,Out)` in the
[operational model](../operational-model-v1.md). `Q0` contains `Request`.
Point-read states are `Admitted`, `Located`, `Read`, `Returned` and `Rejected`.
Insertion uses `Admitted`, `Staged`, `Prepared` and `Rejected`. A `Prepared`
caller may discard the candidate or submit its full images to the existing
same-extent v2 writer on the same file owner for the next generation. A
successful commit permits the caller to use its successor descriptor. The
caller owns its root metadata, visibility, reservations, retention and recovery.

## Point tokens and locators

The key token is eight bytes, the little-endian encoding of the BIGINT's
unsigned modulo-2⁶⁴ conversion. This is one-to-one for the entire signed
domain. The index orders the opaque bytes lexicographically. This ordering
is solely the tree's point-token ordering and has no SQL range semantics.
An index leaf's existing little-endian 64-bit record field contains
`(page << 16) | slot`. A valid locator consists of a positive one-based
page identifier within 48 bits and a positive 16-bit row slot. A successful
resolution additionally requires that the named page lies entirely inside
the committed payload. The last partial payload page cannot be a row page.

## Guarded transitions

| Transition | Guard, action and outcome |
| --- | --- |
| `Request → Admitted` | Describe the file and require its current generation. Propagate file health errors and reject staleness with `conflict`. Check bounded nonempty schema and exactly one non-nullable BIGINT primary column. Malformed caller primary-key shape gives `invalid_argument`. |
| `Admitted → Located/Returned` | Open the point index through existing bounded generation-checked traversal. Preserved traversal errors reject. An absent leaf entry returns an empty result. A present entry yields its locator. |
| `Located → Read` | Check the reached locator and that its page is a full committed extent before subtracting one from its ID. Copy the row page at the admitted generation into private scratch. Open the checked row-record view and retrieve the live slot. Invalid reached coordinates, page structure or absence of the reached slot are `corruption`, distinct from an index miss. Preserve file health and generation errors. |
| `Read → Returned` | Decode the exact slot bytes with the typed record codec and caller schema. Require that the resulting primary value equals the BIGINT probe. A mismatch or malformed stored row is `corruption`. Return an owning row. |
| `Admitted → Staged` | For insertion, check that the generation has a successor and the proposed one-based row page is a full committed extent. Reject a reservation list larger than 33 entries before scanning it. Reject any reservation naming the row page, including unused positions. Encode the row through the shared codec within page geometry. Read the target row page into a private owned image and insert a new slot using the row component. Malformed data or objects, invalid caller arguments and lack of space preserve their component's errors. |
| `Staged → Prepared` | Prepare the index insertion against the same source generation with the token from the row's primary value and its newly issued locator. The planner checks visited path and reservation constraints and rejects duplicate keys. Move the private image and planned index images to an owning candidate sorted by one-based page ID. Produce the planner's root and height with expected next generation. |
| Active state → `Rejected` | Reject invalid arguments and errors at the first failing guard. Private allocations unwind and `bad_alloc` is reported as `limit`. The committed snapshot, existing row bytes, tree, root visibility and reservations are unchanged by either call. |

## Invariants and witnesses

The caller serializes access and retains reservations exclusively across
planning and any submission. Reservations are disjoint from live row and
index pages and from every retained root, including pages unobserved by a
point operation. The row target may contain live slots of the same page
lifetime. Its private insert preserves their original IDs and bytes. Page
allocation, page reuse, overflow values, index scan order and structural
deletion remain separate obligations. The component does not inspect or
modify a SQL transaction or its statement budget.

Point lookup reads at most the bounded tree height plus one full page and
uses bounded page scratch. Planning has the existing 16-level tree limit
and index image bound, plus one row image. No source borrow survives
planning or lookup. The caller submits sorted distinct zero-based IDs and
live immutable image bytes to the v2 writer. A stale submission retains the
existing generation rejection, and failures after WAL arm retain the v2
indeterminate outcome and reopen rule. The component acquires no lock or
native handle, supplies no retry or cancellation, and provides no scheduling
or timing guarantee.

Native refinement witnesses compare exact typed SQL row values read through
multiple row pages and a point index before and after a same-extent write and
reopen. Exercise a duplicate insertion, a stale lookup and plan, malformed
or dangling reached locators, wrong key and table type, bounded row slots,
and a reservation that would alias the row image. Use the existing v2 writer
and SQL catalog compatibility tests for unchanged persisted contracts. The
composition does not select a production SQL query path or open a database
without loading the existing snapshot payload.
