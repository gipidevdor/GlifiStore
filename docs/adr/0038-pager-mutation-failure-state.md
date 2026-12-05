# ADR 0038: arm the Foundation pager failure state before I/O

Date: 2026-12-05. Status: accepted for this bounded prototype increment.

The independent Foundation pager reports an indeterminate outcome for a
failed record write, synchronization or allocation-map publication. A native
operation can begin changing the file before allocating an error message. The
pager must retain its failure state even when that allocation fails.

Arm the live owner's failure state after admission and before the first
mutating or synchronizing I/O. Clear it only after the operation has succeeded
in full. Return `indeterminate` with an empty message if allocating the usual
diagnostic fails. Keep the existing preflight rejection, map adoption order,
file bytes and checked reopen behavior. This pager has separate ownership and
format from the SQL snapshot backend.

The [operational model](../spec/models/storage-foundation.md#independent-pagefile)
defines the stable states and verification obligations. Fault injection must
check the outcome, the unchanged in-memory count and rejection of subsequent
data access.
