# Durable paged BIGINT catalog

- Status [I] implemented following prior review and native verification
- Requirement GFS-DURABLE-PAGED-CATALOG-001
- Decision [ADR 0022](../../adr/0022-durable-paged-catalog.md)
- Composition [typed row values](typed-row-record.md), [paged BIGINT rows](paged-bigint-rows.md), [snapshot commit](incremental-page-wal.md) and [engine transactions](engine-concurrency.md)
- Sources `src/catalog/paged_catalog.cpp`, `src/core/database.cpp`, `src/execution/executor.cpp`
- Witnesses `tests/catalog_tests.cpp`, `tests/engine_tests.cpp`, `tests/fault_tests.cpp`

This model describes the original three-page `GSCAT002` layout and the
current-snapshot SQL probe. The [multiple-page refinement](multipage-paged-commits.md)
defines the additional layout and sparse publication mode.

The database owns one current catalog and one serialized `SnapshotFile`.
File-backed open can request paged writes. Opening a committed paged catalog
also enables that write preference on the open owner. Memory databases and
ordinary file owners without the preference use the existing catalog writer.
Each commit chooses the complete ordinary or paged representation of the
same SQL state before arming the WAL. A paged representation is admitted only
for exactly one ROW table with no base, one nonnullable BIGINT primary key,
1–256 records and inline data fitting the three fixed pages below. Ineligible
catalogs use ordinary encoding and its existing SQL limits. The preference is
owner-local when an ordinary representation is written. The reader accepts
either representation regardless of the preference.

## Bytes and ownership

The v2 payload has exactly three 16 KiB pages in paged form. Page IDs in
catalog descriptors are one-based. All integer fields are little-endian.

| Offset in page 1 | Bytes | Contents |
| --- | ---: | --- |
| 0 | 8 | `GSCAT002` |
| 8 | 8 | Catalog generation, equal to the snapshot generation |
| 16 | 4 | Length of the schema bytes |
| 20 | 4 | Logical row count |
| 24 | 8 | Index root ID, 3 |
| 32 | 4 | Index height, 1 |
| 36 | 4 | Reserved zero |
| 40 | declared length | Canonical catalog schema echoing the generation, with precisely one ROW table and no base or delta rows, encoded by the existing schema-bearing catalog codec |
| remaining | to end of page | Zero padding |

Page 2 is one checked `GSR1` row page with exactly the declared number of
live slots in insertion order and canonical typed record bytes. Page 3 is
one checked BIGINT point-index leaf with no successor. Exactly one leaf
entry per live record binds the canonical point token to that record's
exact page and slot. The checked leaf orders opaque key bytes. Its order
does not supply SQL signed range order. Page 2 holds the only durable row
values. The current SQL snapshot has its own immutable decoded row owners.

## Transitions and outcomes

Let `M = (Q,D,Σ,→,Q0,Inv,Out)` have initialization at `Opening` for a file
and at `Visible` for a live transaction owner. The stable live state is
`Visible`, with transient `Preparing`, `Persisting`, `Decoding` and
`Probing`; file failures can enter `Indeterminate` under the v2 contract.
Data includes the bound catalog, schema, immutable transaction snapshot,
optional committed root, source and target generations, and private bytes.

| Transition | Guard, effect and outcome |
| --- | --- |
| `Opening → Decoding → Visible` | Open and recover through the current v2 owner. Decode ordinary bytes with the existing reader or validate the paged extent, metadata, canonical schema/padding, exact live typed slots and all leaf bindings. Require both stored generation fields to agree with the v2 generation. Malformed data returns `corruption` with no SQL owner; checked allocation failure returns `limit`. |
| `Visible → Preparing` | Permit only the existing validated, conflict-checked next-generation SQL commit under its writer mutex. When paged writes are enabled, prepare a complete paged candidate, or choose ordinary encoding for an ineligible shape or inline extent. Keep fixed-offset patches on ordinary owners using the existing path. Paged writes never depend on flat row offsets. |
| `Preparing → Persisting → Visible` | Prepare publication and use the existing complete-payload commit. The v2 WAL covers schema/root, records, leaf and generation as one payload. Publish catalog and derived committed root after acknowledgment. A definite rejection retains the prior root and restorable working metadata. An armed failure retains the current poison, transaction and reopen rules. |
| `Visible → Probing → Visible` | After normal SELECT binding admit only an ordinary non-windowed point equality on the BIGINT primary column with column-only projections, including expanded star. Try the existing commit mutex. Use the file only when the immutable transaction catalog is exactly current, root-bearing and healthy. The indexed lookup copies its result while serialized, then releases the mutex. Missing entry means no row. Read a hit through the checked slot and use ordinary projection/output code. |
| `Visible → Visible`, ordinary route | Unsupported SELECT shapes, a private working catalog, older pinned state or unavailable mutex use the existing evaluator over the appropriate ordinary row view. Preserve visibility, owned results and binding failures. |

The admitted SELECT owns at most one output row and its stored typed bytes.
It charges all logical predicate steps and the original projection steps.
The row and shape caps are below the statement work and result-cell bounds
for this admission. The projected-byte limit still applies, including to
repeated TEXT projections. Column-only projection contains no fallible arithmetic.
No row-window, group or ordering behavior moves to the new route. Lookup
cannot borrow from the mutable file cache outside the lock. A stalled
writer does not require blocking for this optimization.

Validated full-page extents and bounded counts precede unchecked ordinal
access. Reopened leaf entries and live slots form a bijection. The existing
v2 recovery selects either the exact old or target payload according to the
WAL state. Tests exercise ordinary and paged reopen, canonical rows and
schema, invalid root and locator metadata, SQL hit/miss, stale and private
reads, fallback shapes, writer failures and deterministic WAL stop points.
Multi-level durable roots, page allocation/recycling, lazy database open,
and sparse mutation over the paged layout remain separate obligations.
