# ADR 0027 — Claim the native WAL handle before admission

- Status accepted for the v2 and v3 file owners
- Authorities [v2 WAL model](../spec/models/incremental-page-wal.md), [v3 file foundation](../spec/models/v3-file-foundation.md)
- Refines [ADR 0025](0025-v2-wal-namespace-admission.md) and [ADR 0024](0024-final-paged-htap.md)

Distinct main paths can have sidecar directory entries that resolve to the
same native file. An empty WAL has no encoded identity to distinguish such
aliases. Exclusivity of the main file alone permits two independent owners
to retain the same WAL and to truncate or overwrite each other's transactions.

After acquiring the main file's nonblocking exclusive lock, an opener tries
the same lock on its existing or newly created WAL handle. The lock is taken
before WAL inspection, cleanup or recovery and retained across the returned
owner's entire lifetime. Contention returns `busy` and closes the provisional
handles. A v3 create that has already installed the main preserves its
existing `indeterminate` outcome if post-install WAL admission fails.

Acquisition uses two nonblocking requests in main-then-WAL order. Aliases
cannot create a lock wait cycle. Normal close, process exit and failed
admission release acquired claims. The caller still coordinates namespace
replacement while a handle is live. Successful opens preserve identity
checks, directory binding, durable ordering, layout and WAL bytes.

Native tests give two valid main files a shared empty sidecar, verify `busy`
before recovery or writes, then hand off the WAL after releasing the first
owner. They compare both main files and the empty WAL byte for byte.
