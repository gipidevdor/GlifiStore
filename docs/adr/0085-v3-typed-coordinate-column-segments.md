# ADR 0085 — Encode immutable exact typed column segments

Accepted for native qualification on 2026-12-22 for GFS-STORAGE-001,
GFS-FINAL-PAGED-HTAP-001 and GFS-TX-001.

The V3 column segment already owns its stable row identities, versions,
radix directory, checked signed delta blocks and validity. Extend it to
admitted exact-coordinate schemas with at most 32 columns. A physically
typed column uses one signed 64-bit coordinate and the existing NULL
bitmap. Admit BIGINT, BOOLEAN, DATE, TIMESTAMP, declared DECIMAL with
its exact scale and coefficient domain, civil and zoned TIME and
TIMESTAMP, and the admitted interval coordinates. Validate each actual
typed value's domain and declaration on write and every present lane
of each reached typed tile on read. REAL, TEXT and unsupported mixed
shapes retain row placement.

Use manifest mode three with the same canonical witness and directory
geometry. Each reached column group records the existing stable schema
type tag as a little-endian u32 in word 44. Verify the tag against the
actual column schema and original qualified segment owner. Extend the
existing adjacent-column carrier mapping under the bounded extent
predicate. Reuse the same signed delta block and its canonical validity,
padding and width checks. The BIGINT-only modes zero through two retain
their exact original geometry, bytes, null and native acceleration
contracts. A non-BIGINT value cannot be exposed through an integer
projection or selection.

The ordinary checked row source, physical placement and typed key
authority are unchanged. Metadata-only earlier V3 consolidation can
upgrade to physical typed columns where the actual admitted schema and
extent agree. Pure layout publication retains the original logical
revision only under its private exact source witness. The same row
directory, immutable epoch and WAL authority govern publication and
recovery. Full storage verification checks every typed coordinate,
including storage hidden by row overlays.

The [typed coordinate segment model](../spec/models/v3-typed-coordinate-segments.md)
defines the wire refinement, type laws, guarded transitions, source
bounds and verification obligations. Any numerical range kernel or
further parallel mixed representation requires its own reference
equivalence and native qualification.
