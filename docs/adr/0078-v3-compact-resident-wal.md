# ADR 0078 — Compact resident V3 redo framing

Accepted for local native qualification on 2026-12-22 for GFS-STORAGE-001,
GFS-TX-001 and GFS-FINAL-PAGED-HTAP-001.

A small checked immutable resident plan with an alternating target can
write a consecutive compact WAL stream by omitting the canonical zero
suffix of each complete page image. The header explicitly identifies the
mode and exact stored frame extent. The original full-page quota,
logical checksums, identities, frame order, complete after-images and
synchronization barriers retain their existing contract. Replay
reconstructs the exact complete frames from bounded checked coordinates
and applies the existing allocation and alternate anchor authority.

The ordinary framed path retains its bytes for unsupported or unprofitable
inputs. In contrast with the positional sparse transfer considered in
[ADR 0073](0073-v3-sparse-canonical-wal.md), this transport reduces the
logical stored WAL extent without gaps. The local paired native observations and integrated recovery/fault
verification qualify the admitted default. Writer tail and bulk resource
controls retain their measured residual gaps. Fixed protected host admission
and physical power-loss qualification remain open.

See the [operational model](../spec/models/v3-compact-resident-wal.md) for
the exact format, quota, failure and ownership invariants.
