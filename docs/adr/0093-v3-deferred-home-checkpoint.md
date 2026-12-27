# ADR 0093 — Bounded deferred home checkpoints

## Decision

For native optional qualification, use complete bounded redo as the durability
authority for fresh immutable successors. The writer transfers their home pages
before publication while delaying main-anchor synchronization until an explicit
checkpoint, prefix bound or incompatible publication. Acknowledgement requires
successful WAL synchronization and synchronous home transfer. Snapshot reads use
the existing main-file resolver. Recovery validates and replays all complete
records of the exact chain before settling its final anchors.

The new WAL discriminator is necessary because the older retained profile
requires every record's home boundary to be synchronized before accepting its
successor. Main page encodings and transactional authority remain unchanged.
The [operational model](../spec/models/v3-deferred-home-checkpoint.md) defines
admission, bounds and failure outcomes. The synchronous full-image and metadata
COW transports remain available. Default adoption and physical device
qualification require separate native evidence.
