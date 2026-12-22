# File-owned V3 root epochs

- Status [I] implemented and locally verified on macOS arm64.
- Requirements GFS-V3-ROOT-EPOCHS-001, GFS-STORAGE-001 and GFS-TX-001.
- Decision [ADR 0053](../../adr/0053-v3-file-root-ownership.md).
- Composition [root epoch registry](v3-root-epochs.md),
  [file foundation](v3-file-foundation.md) and [cold SQL reads](v3-paged-sql-read.md).

The file owner is the only authority for issuing root epochs usable by its
snapshot reader. Each registry and its immutable epochs retain one private
scope token. Membership compares scope-token identity. Opening the same
file again creates a distinct file lifetime and scope. The token grants a
root descriptor and no independent authority over the native handle.

| State and guard | Action | Result |
| --- | --- | --- |
| Healthy file, first snapshot acquisition | Create a bounded registry for this file identity. Register its already checked current anchor and root set before storing both owners. | Strong current epoch or a recoverable admission error. Failure leaves the file eligible for another acquisition. |
| Healthy file, registry active | Retain the already owned current epoch. | A snapshot with no allocation or new registry slot. |
| Active registry, validated successor images | Register the checked target anchor and root set before WAL arm. The file's current owner and all snapshot owners stay valid while the target remains private. | A prepared successor or a pre-arm rejection without changes to the main or WAL. |
| Prepared target, successful durable install | Transfer the prepared strong epoch into the file owner. | New acquisitions retain the target. Existing acquisitions retain their original epochs. |
| Healthy active registry, exclusive publication composer | Borrow the current strong owner after installation while retaining the file lock. Capture a strong copy before exposing that epoch through SQL's publication owner. | An already staged root owner with no allocation or failure boundary. |
| Prepared target, indeterminate install | Drop the private successor and follow ordinary poisoned-file rules. | New acquisition and snapshot reads return `indeterminate`. |
| Snapshot read on a healthy file | Require this file's scope, a content role and a valid reference inside the retained anchor. Admit content references against the retained credit list. Validate the reached native page against the retained identity, page ID, birth and expected role. | Copy one checked image or return the first admission and I/O error. Rejection leaves caller bytes unchanged. |
| Snapshot row fault into private scratch | Apply the same snapshot guards, validate the row page envelope in the supplied scratch and consume the checked body's table, schema and slot witnesses in that image. | A checked borrowing row view after one read and envelope check. Rejection after admission may overwrite private scratch and yields no view. |
| File destruction | Release the registry and native handles. | Live epoch handles retain their immutable descriptors and scope. |

File mutation and cache operations remain externally serialized. Checked
immutable snapshot reads can overlap under the
[shared SELECT file authority](v3-concurrent-select.md), including during
[admitted durable transfer](v3-durable-read-overlap.md) with stable metadata.
Distinct holders can release
epochs independently on other threads. The admitted cap is 2 to 4,096
distinct registered generations. It includes the current owner, earlier
owners still held and the candidate being prepared. Releasing the last
holder of an old epoch makes its slot available on a later registration.
A capacity error is retryable. Registration requires linear work in the
cap, scoped read admission is constant time apart from a binary lookup
in the bounded credit list, and one admitted read uses one private page
image. Multiple holders for the same current generation use one slot.
Preparing a target never publishes a descriptor after a WAL failure.
Both main and WAL protocols retain their original persisted bytes and
order. Snapshot contents exclude Reserve images. The file accepts
append-only content and its existing Reserve credits. Further reuse still
needs a checked retirement ledger, protection
for retained generations, and proof that a reused incarnation is absent
from each reachable content graph.

Verify canonical sharing of repeated roots, old reads across publication,
scope isolation during reopen, snapshot rejection for future pages or a
retained Reserve, and stable scratch on failures. At an exhausted registry,
check exact old main and WAL and retry after release. Fault injection must
show that armed errors preserve prior epoch descriptors and reject future
snapshot acquisition and reads through the poisoned owner.
For a private row fault, compare exact validated record values and the
first reached body or envelope diagnostic with the copying path.
