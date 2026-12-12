# V3 direct read into private record scratch

- Status [I] implemented for eager file-backed SQL recovery.
- Requirement GFS-FINAL-PAGED-HTAP-001.
- Evidence [native read and recovery results](../../../engineering/evidence/native-v3-algorithm-review-local-2026-12-12/README.md#caricamento-riapertura-e-memoria).
- Composition [checked V3 file](v3-file-foundation.md),
  [row pages](v3-row-pages.md), [catalog graph](v3-catalog-reader.md)
  and [SQL recovery](v3-sql-catalog-recovery.md).

The logical operator supplies a checked record page to an eager catalog
recovery under its exclusive file authority. Each request is limited to
one exact reference and one fixed-size private scratch image. A previously
checked row view is released before writing over its storage. The typed
result borrows the same image until that view is released for the next
request. No scratch bytes escape to SQL readers.

| State and guard | Action | Result |
| --- | --- | --- |
| Retained catalog anchor admits the reference and page budget | Charge one request. | The original ordered file admission. |
| Healthy file, expected reference and admitted page role | Read the exact physical page into the private image. Check envelope, checksum, identity, birth and role. | A header checked against these exact bytes. |
| Checked row image | Use the header's checked extent to invoke the same row body checks as the raw-byte route. Bind expected table and schema and validate whole-page slot geometry. | The same borrowing view or first body error. |
| Checked row view, expected directory locator | Check exact row identity, version and slot, then decode its values in ordinary encounter order. | The same private SQL row and accounting. |
| Any first failure | Drop the attempted view and terminate the recovering owner. | The same error, with no partially decoded SQL catalog. |

The direct path must derive the checked header from the actual completed
read into the same scratch owner. That owner stays unchanged from the
envelope check through the row view and its typed decoder. A partial
positional read or a failed check may leave private scratch bytes changed.
The checked body entry remains private to the typed opener and file owner.
The copying file API keeps its untouched-destination postcondition on
failure. Generic scans and caller-supplied byte readers retain the
independently checked raw-byte opener.

The work is linear in admitted row-page bytes and slot counts, with one
positional read request, one envelope check and no intermediate page copy
per new record page. Consecutive slots in the same page still share a
checked view. The complete catalog traversal, value materialization,
page-request budget and first-error order remain mandatory. Auxiliary
memory stays bounded by the existing paged traversal and row scratch.
Measured outcomes require matched native Release observations.

Verify equal intact rows and page-request order, exact errors for a bad
envelope, wrong role, stale reference, table or schema mismatch, and a
malformed row slot. Verify that a decode failure exposes no catalog and
the outward copying read still preserves its destination on failure.
