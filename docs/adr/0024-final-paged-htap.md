# ADR 0024 — Adopt the final paged HTAP architecture

- Status accepted as the target design
- Requirements GFS-FINAL-PAGED-HTAP-001, GFS-STORAGE-001, GFS-TX-001, GFS-HTAP-001, GFS-REFERENCE-001
- Contracts [v3 storage](../spec/storage-v3.md), [operation and recovery](../spec/models/final-paged-htap.md), [SQL and HTAP integration](../spec/final-htap-integration.md)
- Composes [native durability](0009-macos-full-sync.md), [concurrency](0003-cpp23-concurrency.md) and [macOS platform boundary](0007-macos-first-platform-boundary.md)

## Decision

The final file path uses one v3 `.gsdb` container and one redo WAL. A committed
generation names one immutable bundle of catalog and allocator roots. The
writer prepares private copy-on-write pages, submits their complete after-images
under the existing WAL ordering, installs both root copies and acknowledges
only after WAL retirement. Individual page checksums and checked references
permit root-only admission and bounded fault-in. Physical page numbers are
paired with their birth generation. Reuse requires the retirement generation
to be covered by the active and durable root floor and the old pins and I/O to
have drained.

V3 fixes the wire geometry at 16 KiB for the first product target. The current
v2 payload CRC and size bound still govern v2 validation. Raising that bound
or deferring SQL decoding alone would keep whole-payload I/O at open and
recovery. After cutover one live file format owns ordinary database opens. An
explicit offline importer can recover a private copy of a v2 main/WAL pair,
then validate and publish a new v3 destination. The importer preserves the
original source bytes. It accepts the admitted `GSCAT001`, `GSCAT002` and
`GSCAT003` payloads through their existing decoders.

One catalog owns schemas and index roots. A row has a stable, monotonically
issued identity within its table. The versioned row directory resolves that
identity to one visible record, column location or tombstone. Index entries
refer to row identity. Point and range navigation share a checked SQL key
comparator and keep their bounds on the pinned root. `ROW`, `COLUMN` and
`HYBRID` share the same visibility rule. A consolidation publishes directory
and manifest changes in the same commit after validating its input versions.

The first implementation uses the current conservative table dependency
checks. Finer row and uniqueness/absence dependencies follow their own
refinement review. Queries use a bounded typed pull executor with a portable
scalar oracle. Existing owning calls collect a complete result or return an
error. A streaming contract adds bounded ownership, cancellation and a terminal
outcome. NEON and Metal sit behind the platform boundary and enter an optimized
route only with reference equivalence and native measurements. CPU owns SQL
semantics, visibility and transaction publication.

## Implementation gates

Implement the v3 codec, bounded WAL replay and root-only open first. Verify
the allocator and pin/reuse transitions before promoting the paged ROW path.
Complete indexed CRUD, overflow and migration before live cutover. Add typed
batches, bounded spill, column placement and snapshot-safe consolidation under
the same roots. Qualification measures the declared capacity and workload
envelopes on macOS after correctness gates pass. The [roadmap](../roadmap.md)
links each gate to its acceptance witnesses. The contracts in this decision
describe planned work and leave SQL conformance and physical durability open.
