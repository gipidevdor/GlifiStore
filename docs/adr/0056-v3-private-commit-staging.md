# ADR 0056 — Stage large V3 commit after-images in private pages

Accepted on 2026-12-12 for GFS-FINAL-PAGED-HTAP-001 and GFS-TX-001.

A large paged writer may keep ordered page images in a private, unlinked
scratch file with an admitted page quota. Small writes may retain the
borrowed memory source. Both use the same checked successor, Reserve ledger,
root validation, canonical WAL encoding and durable installation sequence.

The scratch file is scoped to the preparing writer and has no recovery
authority. A failure during preparation leaves the durable owner usable.
Promotion of the complete resident prefix may transfer its already checked
contiguous images together. The original memory prefix remains owned until
the new scratch owner acknowledges the full sequence.
After releasing that prefix, the SQL producer may retain a bounded resident
tail and promote its complete groups to the private file. The tail remains
owned until each transfer succeeds, and the final suffix can remain resident
through synchronous commit. A caller that needs immediate scratch transfer
keeps that mode. The existing checked image sequence and durable authority
are identical for either strategy.
Once the durable WAL is armed, a failure requires reopen through normal V3
recovery. The main and WAL wire formats are unchanged.

The [operational model](../spec/models/v3-private-commit-staging.md)
specifies the guards and the refinement to a memory-backed commit.
