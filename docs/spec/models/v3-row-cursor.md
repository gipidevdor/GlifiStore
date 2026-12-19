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
