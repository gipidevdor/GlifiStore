# ADR 0026 — Bind the Foundation pager namespace before admission

- Status accepted for the independent Foundation pager
- Authorities [Foundation pager](../spec/pager-foundation.md), [storage model](../spec/models/storage-foundation.md#independent-pagefile), [ADR 0007](0007-macos-first-platform-boundary.md)

An attempt to create a pager may write and synchronize both allocation maps
before the parent directory request fails. The file can remain visible to
the next opener. A retry that accepts valid map bytes without a directory
request could acknowledge later writes while namespace binding is unresolved.

A fresh attempt synchronizes the new allocation maps before requesting parent
directory synchronization. For an existing file, the owner validates the
selected map and its extents before making that request. Either mode returns
the pager only after the request succeeds. A returned binding failure yields no
owner and leaves any complete map bytes available for checked retry.
Reopening issues no data write. Allocation ordering, map selection and
on-disk bytes keep their existing contracts.

This is a checked request on backends with directory support. Physical
qualification and recovery from damaged or partially initialized maps remain
open.
