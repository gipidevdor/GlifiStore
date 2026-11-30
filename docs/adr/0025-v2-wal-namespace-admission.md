# ADR 0025 — Bind the v2 WAL namespace on every open

- Status accepted for the v2 owner
- Requirements `GFS-PAGE-WAL-001`, `GFS-STORAGE-001`, `GFS-MACOS-001`
- Prior model [complete lifecycle](../spec/models/incremental-page-wal.md#complete-lifecycle)
- Refines [ADR 0008](0008-incremental-page-wal.md) and [ADR 0009](0009-macos-full-sync.md)

Creating the WAL sidecar makes a directory entry visible before the parent
directory request can succeed. A retry could find this still-visible sidecar
and skip the directory request, then begin replay or accept a writer with
an unresolved namespace outcome.

After admitting the main file, synchronize the new WAL file when one was
created. Synchronize the WAL parent directory for either a new or an existing
sidecar before classification and before returning a usable owner. Keep the
existing pre-apply WAL file synchronization for complete replay. A failed
binding returns the native error before recovery writes. The next open owns
the retry. Commits retain the bound WAL name throughout the owner lifetime.

This adds one parent request per reopening on Darwin and preserves the v2 wire
bytes, commit barriers and sidecar name. [ADR 0029](0029-apple-only-product.md)
removes the former non-Apple backend and its directory-sync capability limit.
Focused injected errors and exact file witnesses
exercise binding on open and replay. Physical persistence of the directory
entry remains a qualification obligation.
