# V3 row directory cursor

- Status [I] implemented and locally verified for the internal V3 scope.
- Requirement GFS-V3-ROW-OPS-001.
- Evidence [native checks](../../../engineering/evidence/native-v3-row-operations-local-2026-12-07/README.md).
- Decision [ADR 0048](../../adr/0048-v3-sql-cutover.md).
- Composition [V3 catalog scanner](v3-catalog-reader.md) and
  [final integration](../final-htap-integration.md).

## Authority and transitions

The caller supplies one immutable retained anchor and one checked table
descriptor. Its synchronous reader fills one requested page. The cursor
retains the root epoch and copies its callback. The caller keeps the
callback's borrowed dependencies valid for the cursor's lifetime. A
cursor owns its traversal pages and emits owning row locators. A locator
has no authority once its checkpoint is released.

For a native binding, the cursor instead borrows the serialized file owner
and copies a synchronous read-admission callback carrying the remaining
caller's shared page allowance. The caller retains both dependencies until
the cursor is destroyed. Native admission checks the same path and local
page budget, then invokes the shared allowance exactly once before asking
the file to read its checked directory view under the retained epoch. The
file alone can construct the view from its checked envelope and body. A
generic callback returns bytes and always undergoes full directory opening.
The cursor retires a frame's previous view before reusing its scratch. On an
admission, I/O or decode failure, no new frame is installed and the cursor
reports the encountered rejection, releases its traversal state and closes.
The frame's old bytes are private and need not survive a failed native fault.

| State and guard | Action and result |
| --- | --- |
| Start | Validate the anchor, table ID, logical revision, directory reference and reader. An admitted empty directory ends immediately. No row value is loaded. |
| Descend | Charge one page visit before invoking the reader. Check the directory page's extent, binding, exact lower fence, inherited exclusive upper fence and decreasing level. Extend the private stack by one checked level. |
| Exact seek on a fresh private cursor | Choose the predecessor child at each checked branch and the exact slot in its checked leaf. Retain the checked path and its successor positions. A miss or error terminates this private cursor. The first subsequent advance charges and checks the selected locator itself. See [dense range reads](v3-paged-ordered-and-aggregate-select.md#dense-native-construction-witness) for the full-source proof and speculative fallback. |
| Visit | Consume the next entry from the current leaf. Check strictly increasing RowId, high-water mark and version against the bound table. Skip a tombstone. Return the complete locator of a live row without reading its payload. The caller controls subsequent row-value I/O. |
| Synchronous complete visit | Traverse the same admitted path and leaf entries. After each checked live locator, invoke the borrowed visitor and settle its result before checking any next entry or page. The visitor does not retain the locator, reenter the cursor or change the epoch. The outcome is the same ordered locator sequence, page and row visits, or the first directory or visitor failure. The terminal cursor releases traversal state. |
| Ascend | Reuse or release finished node storage. Continue with the next checked child in encounter order before requesting another row. |
| End or reject | An exhausted cursor returns end on future calls. A rejected read releases traversal state and closes the cursor. The first call reports its checked error and emits no partial locator. A subsequent call after rejection reports closed. |

Page identity and ownership checks precede address calculation. Page and
logical row budgets are separate. A caller that stops before the next
locator incurs no I/O for that locator. A scanner cannot infer a live count
from the identity high water. Visibility and row payload decode stay under
the same retained snapshot at the later consumer.

For `P` visited directory pages, `R` examined live or dead entries and
height `H`, traversal takes `O(P + R)` fixed-profile work and at most
`P * 16 KiB` of physical reads. If height is varied, active-path alias
checks add up to `O((P + R)H)` comparisons. A lookup against
`C` retained reserve IDs costs `O(log(C + 1))`. The current profile
bounds `H` to 32 and `C` to 256. Auxiliary space is `O(H)` pages and
positions. Emitted locators own constant space. There is no materialized
row-count-sized array. Include empty, wide and fragmented trees, exact
budgets, early stop, corruption and terminal read-error witnesses.
The individual-step reader returns directly after the first checked live
locator; the complete visitor loops over remaining slots of an admitted leaf
without an intervening return to the caller. Both use the same descent,
child selection and per-entry admission transitions. They differ only in
whether the consumer settles a locator before returning or before continuing
within a synchronous call. The complete visitor requires one bounded callback
owner, constant per-entry scratch and no extra pages. Visitor rejection
consumes only the prefix through that locator. Tombstones, exact page and
row budget boundaries and competing read and locator failures have the same
positions as in the individual-step reader. A short read never visits a
later slot or opens a later page before its caller requests another locator.

## Checked leaf coordinate and record-reference reuse [I]

A checked leaf has positive, strictly increasing RowIds and positive row
versions no greater than its qualified page birth. After opening the leaf
under its actual parent fences, if its minimum exceeds the preceding visited
RowId, its maximum fits the table identity high water, and its birth fits the
table revision, every slot already satisfies the table coordinate checks.
The immutable local representation and the three bounds imply the original
per-entry RowId and version predicate. This proof includes tombstones. It
does not establish any correspondence with a row-record slot or index key.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Open a checked leaf and all three bounds hold | Mark its private frame as having admitted table coordinates. | Each subsequent visit still debits the original row allowance, decodes its locator and advances the previous RowId. The table-coordinate comparisons can be omitted. |
| Any bound declines, including a newer physical directory than the logical revision | Use the original per-entry coordinate checks. | A later invalid slot cannot reject ahead of an earlier payload, visitor or row-visit failure. |
| Live record locator on an active path | If its exact PageRef differs from the last successful record reference in this frame, check the existing content-range, credit and active-path predicates. Retain the reference only after success. | A repeated reference on the same active immutable path satisfies those same predicates. Every locator's slot, record identity, version and payload retain their original later admission. |
| Descend or reuse a frame, rewind, end, reject or destroy | Discard the frame's previous local facts. | No reference or coordinate proof crosses a replaced path, table, generation or owner. |

The full census shares the coordinate proof with the row cursor. Its
directory edge, counted subtree, record, index and canonical footprint
checks remain in their original encounter order. The proof consumes constant
work and space per leaf; reference reuse adds one PageRef per active frame
and at most one checked reference lookup per consecutively reached record
page in a leaf. For `R` visited entries and `T` reached record-reference runs
the additional active-path checks are `O(T H)`, with `T <= R` and `T = R`
in the fragmented worst case (plus the original directory descent checks).
No persisted trust, speculative I/O, work-budget reduction or new resource
authority arises. The ordinary row and page allowances remain charged.

Verify exact locator sequences on split leaves, changed table revision and
older pinned roots, reused record references, tombstones, wrong later slot,
competing first errors and row/page allowance boundaries against the
individual callback reader. A native timing qualification must separate
cold complete traversal from indexed and retained-control accesses.

The proof is synchronous under the cursor's borrowed image and pinned
descriptor. Exact seek installs a fresh private path and can start later
inside the admitted leaf. The proof covers all suffix keys because checking
the entire leaf is stronger. An invalid upper bound or a page newer than the
logical revision invokes the ordinary ordered slot checks, including on an
otherwise valid intervening locator. Reference equality includes both
physical ID and birth. A new frame on descent starts with the null reference
which cannot be a valid record page. No newly cached locator can grant page
access or waive the record reader's page-role or identity checks.

The [checked leaf contract](../../../src/storage/paged/rows.hpp) binds the
original immutable bytes. The [directory cursor](../../../src/storage/paged/row_cursor.cpp)
resets both local facts at every descent. The [catalog census](../../../src/catalog/paged_catalog_reader.cpp)
uses the same coordinate predicate after ordinary edge admission.
[Row-cursor tests](../../../tests/paged_row_cursor_tests.cpp) compare step
and synchronous diagnostics for delayed RowId, version and address errors
at an exact competing visit allowance. They also replace a path above a reused
leaf frame so a formerly admitted record ID collides with a new ancestor.
The callback must stop before that conflicting slot and before a competing
later page read. The first reached payload check remains a separate obligation.

## Compact record access in an admitted leaf [I]

Once whole-node admission has succeeded, a checked compact leaf with an
in-range ordinal and record tag has already passed the packed slot, page ID,
birth and revision checks. Decode its two retained fields with the same
little-endian unpacker as admission and construct the record locator directly.
Invalid ordinals or branches still yield no entry before addressing wire
bytes. Legacy leaves and other tags retain their ordinary checked decoder.
The admitted node borrows immutable bytes under its original owner. No scratch
or witness can outlive that owner.

An ordinary complete traversal charges each visited slot independently.
The direct accessor preserves the locator and table checks, tombstone and
segment handling, competing visitor errors, page allowance and exact payload
identity. It does constant work per admitted slot and retains constant private
state, including on fallback. No new allocation, I/O, persisted claim or
sublinear cold-absence proof follows. Compare compact and legacy records at
packing boundaries, nonrecord tags, malformed late slots and partial leaf
resumption. Time the unrelated mutation and later-miss controls separately.

## Checked record borrowing across repeated references [I]

A slot lookup starts with an admitted immutable RowPageView and a one-based
ordinal. Reject zero and any ordinal above the checked count before computing
the slot offset. Ordinary and relative packing use the same validated slot
width, first identity, incarnation and byte range as the scalar accessor.
A row locator still owes the independent exact identity and revision check
before the caller may decode its body.

The table reader has two states under one cursor and epoch. Empty borrows no
view. Resident(P) borrows the image for precisely P. A same-page step reuses
that immutable view. Switching pages first resets both reference and view.
A failed transfer returns its original error and leaves Empty even if the
scratch input was partly overwritten. Only checked success installs the
view followed by its reference. No locator or epoch can retain a payload
beyond the next transfer. Opening the page costs one admitted read and
ordinary page validation; subsequent qualified slots cost constant time and
constant private space. This refinement adds no cross-owner proof. A full
cold negative still requires each live slot and every corresponding budget.
Compare slot zero, UINT16_MAX, one past end, both encodings and late directory
mismatch against owning decode. Reader lane demand, physical order and first
failure must be identical.

## Checked record runs for terminal visitors [I]

For a serialized native row-only terminal scan, a caller may also supply a
synchronous record-run visitor. The ordinary visitor remains mandatory.
The selected leaf must already cover the previous RowId, high-water and
revision bounds, and the remaining visit budget must cover its entire
unconsumed suffix. Otherwise use ordinary visitation for the suffix.

At the current slot, inspect only already validated compact directory bytes.
Start a run only on a record. Require equal version, equal page identity and
birth, and unit-step RowIds and one-based slots. Limit the length by the
remaining slots in the packed address and by the leaf end. Check increments
without wrap. Stop before any mismatch. No speculative payload access, page
admission, callback, diagnostic or allocation occurs during recognition.
A singleton, tombstone, segment reference or legacy slot keeps ordinary
visitation. Admit the shared record reference against the epoch and active
path at the first row, exactly as with a scalar visit. The table owner and
path cannot change in the callback. A successful visit consumes the exact
run length and advances the previous RowId to its last identity. An error
closes the terminal cursor immediately, leaving no resumable budget or
retained absence proof. Every callback is synchronous and non-reentrant.

At most one lookahead beyond each accepted run is examined. Recognition
costs O(N) for N directory positions, O(1) additional space and zero I/O.
A run of K records removes K−1 visitor calls and repeated page checks.
Arbitrary placement may reduce every run to one. The complete authoritative
walk, exact logical charges and first error remain the scalar oracle.

### Compact directory validation by unit strides [I]

Given a checked body extent, previous key, and a valid first compact record,
recognize only exact successors with the same tag, version and page birth,
and both identity and packed address incremented by the lane. Bound the group
by slots left on that page and reject arithmetic wrap before using the end.
The head proves the common page, revision and positive slot. Unit steps
prove strict ordering and the last slot proves all physical bounds.
Advance the live count and previous key by the proven prefix. A mismatching
or unprovable group replays individual checks in wire order, preserving
the first error. No branch or legacy node uses this proof. Reuse the
same recognition when the cursor later requests a run. At most one extra
lookahead per group plus bounded replay, O(R) slot work, O(1) scratch,
unchanged transfers. Check slot overflow, RowId wrap, version transitions,
branch counts and tombstones.
