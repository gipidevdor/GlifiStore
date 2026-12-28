# ADR 0082 — Publish bounded net edits through the paged path union

Accepted for native qualification on 2026-12-22 for GFS-TX-001,
GFS-STORAGE-001 and GFS-FINAL-PAGED-HTAP-001.

The private bounded keyed write set already records the original and
current sides of each changed key. Publish the exact admitted net edits
without reconstructing unrelated rows or indexes. For one checked
fixed-width unary BIGINT table, retain the established singleton and
unchanged-key replacement paths, and admit at most 64 distinct keys to
the general net planner. Its directory has at most twice that number
of new locator changes. Each original key and RowId is rebound to its
exact version and location. A same-key reinsertion changes identity
even when every cell is equal to the original. A canceled private
identity still contributes to the monotone assigned high water.

Merge the ordered identity changes through the union of reached row
directory paths, preserving untouched qualified links and record
locations. Pack only the admitted replacement and inserted records.
Merge changed signed key mappings through the exact primary-index
path union, retaining the entire index for unchanged identity mappings.
Recompute affected fences, balance interior primary splits, pack a
proven increasing suffix, and collapse a single-child root. Reject a
retained link into a displaced path. A nonroot single-child index
branch requires sibling redistribution under ordinary preparation.

The checked predecessor owner, row count, schema and physical layout
remain authoritative. A retirement of an original identity from a
consolidated prefix delegates to the ordinary demotion route. Larger
net sets, unsupported layouts and a declined bounded physical plan
retain ordinary complete replacement with its existing diagnostics.
Allocation credits, immutable epoch references, the V3 wire codecs,
WAL preparation, durable acknowledgement and recovery boundaries are
unchanged. No intermediate tree root or cell is exposed.

The [bounded write-set model](../spec/models/v3-sparse-transaction-write-set.md)
defines identity, logical work, ordered preparation, fallback bounds,
snapshot and fault verification. Native evidence qualifies the exact
admitted workloads independently of this architectural decision.

## Bounded variable payload refinement

Admit the [inline payload profile](../spec/models/v3-private-paged-sql.md)
to the existing 64-key replacement union. Only exact identity-preserving
replacements may use it. Pack TEXT through the ordinary typed inline
codec and reuse the checked directory planner. Preserve the existing
single-row route, the fixed-width structural restriction, table-scoped
conflict checks and the complete replacement fallback. Native evidence
for this extension is pending.
