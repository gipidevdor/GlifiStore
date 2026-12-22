# ADR 0081 — Retain consecutive fully installed small redo records

Accepted for native qualification in the optional profile for
GFS-STORAGE-001, GFS-TX-001 and GFS-FINAL-PAGED-HTAP-001.

Each durable publication continues to install and fully synchronize both
its complete WAL record and its main after-images and parity anchor
before acknowledgement. Permit small eligible alternating records to
append to a bounded complete retained WAL prefix, amortizing the
sidecar truncation synchronization. The single native WAL owner admits
at most eight records and at most 1 MiB cumulative logical full-record
extent, subject to the existing owner quota. Reserve allocation changes,
large records and mirrored publication retain the original retirement
path. An explicit checkpoint retires the installed prefix and is
retryable before any new publication.

Header byte 111 distinguishes this retained mode and is protected by the
ordinary checksum. The ordinary form retains its exact one-record extent.
Recovery checks every complete retained record and each exact successor
binding, then uses the newest complete record and the existing anchor
and root transition authority to replay and repair. An admitted short
suffix has no publication authority. Existing readers of the old
format reject a nonempty retained-mode WAL. All main data and anchor
bytes remain unchanged.

The [operational model](../spec/models/v3-retained-redo-prefix.md)
defines the owner, transitions, bounds, recovery and qualification
obligations. This implementation preserves synchronous home installation;
deferred home checkpoints, group acknowledgement and a reader WAL
resolver remain separate architectural refinements.
