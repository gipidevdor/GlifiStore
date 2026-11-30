# ADR 0022 — Store a bounded BIGINT root in the v2 catalog

- Status accepted for the opt-in, bounded SQL path
- Requirement GFS-DURABLE-PAGED-CATALOG-001
- Prior model [durable paged catalog](../spec/models/durable-paged-catalog.md)
- Composition [ADR 0021](0021-typed-paged-row-components.md) and [ADR 0008](0008-incremental-page-wal.md)

A file owner can opt in to a paged representation for one small ROW table
with a BIGINT primary key. The catalog's metadata, typed record page and root
leaf share one payload and one v2 WAL commit. The schema uses existing catalog
fields. Only the record page persists row values. Ordinary catalog bytes
remain readable and are the default for existing applications. Ineligible
shapes fall back to the ordinary writer. The new magic makes earlier readers
reject the paged representation as an unsupported catalog payload.

Reopen validates the descriptor, every row and its exact leaf binding. It
rebuilds the current immutable SQL row view. Admitted current-snapshot point
queries can follow the published root under a try-lock on the existing writer
mutex and return owning values. Pinned older views and private writes use their
own row snapshots. The page choice enters visibility only when the existing
WAL commit acknowledges success. Payload geometry and durability still follow
the v2 container. This increment adds no second commit authority or file.
