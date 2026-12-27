# ADR 0100 — Consume private staging after the last physical use

## Decision

Keep the borrowed staged commit and existing synchronization protocol.
The ordinary catalog publication may transfer its exclusive private image
owner to the consuming staged transport. Once the complete ordinary WAL
record has been transferred, or once the metadata-intent home transfer has
completed and matched its checked digest, close the unlinked scratch owner
before the subsequent durable synchronization. Every preceding pre-arm and
armed check and actual read still executes in its original order. The
remaining durable transport borrows no source buffer, and recovery continues
to use the existing complete record and main boundary.

The [operational model](../spec/models/v3-consuming-staged-publication.md)
defines the ownership and no-longer-borrowed invariant, failure outcomes,
resource bounds and native witnesses. This is a private transport refinement
with unchanged persisted encodings and full-sync requirements. The observed
performance and physical media qualification remain separate obligations.

For native public SQL, admit the existing metadata-only COW protocol by
default for large fresh-tail candidates of at least 4,096 complete logical
frames, under the same exact independent placement, credit, ledger and
predecessor checks. The public `enable_large_cow_commit` preference controls
this automatic policy. The explicit `enable_cow_commit` option retains its
broader eligible domain, and an explicitly selected sealed mode excludes the
automatic COW choice. Low-level File owners keep their original defaults. The
full-image WAL byte quota remains authoritative even for the 160-byte record.
The model records native qualification of the dispatch threshold, equivalent
ordinary and explicit COW controls, and independent physical-media obligations.

The [paired bulk evidence](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/bulk-consumption-results.md) covers 72 observations and the native requested-I/O witness. The automatic million-row durable paired ratio is 0.798 with a write ratio of 0.674. Explicit ordinary and COW controls keep their own boundaries. The 10k default paired ratio is 1.083 with identical ordinary write volume. Native default admission remains restricted to its checked large fresh-tail domain.
