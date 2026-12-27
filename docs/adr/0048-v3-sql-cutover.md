# ADR 0048 — Retire the SQL snapshot format at the V3 cutover

Accepted on 2026-12-07 for GFS-FINAL-PAGED-HTAP-001.

The SQL runtime uses the V3 paged file as its sole durable
authority. The catalog root, row and index roots, and recovery use the
same V3 publication protocol. The existing SQL parser, typed comparison
and expression evaluation remain shared. Open rejects unsupported main files before accessing their WAL.

The SQL cutover uses checked V3 creation, recovery and typed publication.
The resident view includes the consolidated prefix and compound-key
validation. [ADR 0052](0052-v3-paged-sql-read.md) adds cold paged reads
for supported SQL on the same V3 root, with deferred materialization
for resident operators. General page-backed execution, compaction with
page reclamation and a physical compound index remain part of the
[final integration contract](../spec/final-htap-integration.md).
The native performance invariants remain a separate qualification gate.

The first [V3 catalog admission model](../spec/models/v3-live-catalog-preparation.md)
defines checked opening, ordered composite schema metadata and atomic addition
of native catalog tables. These components preserve the V3 root and WAL
contract. Cutover status is separate from their local verification.

The [primary row erasure](../spec/models/v3-primary-row-erasure.md) composes
a tombstone and index repair into one V3 generation. The [row cursor](../spec/models/v3-row-cursor.md)
provides a bounded locator source for later SQL integration. These paths
retain the same catalog and WAL authority.

## SQL publication contract

The [public SQL publication model](../spec/models/v3-public-sql-publication.md)
binds the installed SQL API to the native V3 owner. A prepared SQL catalog
is a private or published view of that authority. SQL statements within
one transaction stage together. The final state of every changed table
and its layout are written in one V3 generation. Unchanged table roots
remain shared. The canonical SQL view and declared execution limits
continue to govern statement validation.

The [catalog writer](../spec/models/v3-sql-catalog-publication.md) persists
typed records and checked unary indexes under the V3 root. The optional
table descriptor prefix preserves the consolidated SQL layout on reopen.
Consolidation carries forward the existing immutable record and index
roots and changes the prefix in its own V3 generation.

The [SQL point update model](../spec/models/v3-sql-point-update.md) refines
the public publication path. An admitted unary BIGINT lookup that changes
one inline record preserves the exact key, RowId and index root. It copies
only that record and the required directory and name paths under the same
V3 WAL authority.
