# Catalog validation without a payload buffer

- Requirements GFS-ARCH-001, GFS-STORAGE-001 and GFS-MODEL-001.
- Sources [catalog validation](../../../src/catalog/catalog_validation.cpp) and [catalog limits](../../../src/core/state.hpp).

A synchronous validation borrows a stable catalog. Its private state is
the current table, traversal position, cumulative cell and byte counts
and bounded key membership. The returned byte count is a logical SQL
charge. V3 page and WAL extent admission uses the paging contract.

| State and guard | Action and result |
| --- | --- |
| Admit a catalog | Check table count, then visit tables in catalog order. |
| Visit a table | Check its schema, segment dimensions and global cell contribution before using row or column coordinates. |
| Visit a cell | Check its exact schema type, nullability and applicable bounds. Check primary keys at their prescribed encounter positions. |
| Account bytes | Require the charge to fit in the remaining 320 MiB logical budget before adding it. |
| Complete | Return the exact charge. The changed-table mode can also install privately prepared key witnesses. |
| Reject | Return the first checked failure and discard the temporary witnesses. No catalog is published. |

For a native non-null BIGINT span, admitted dimensions prove that its
cells each contribute nine bytes. An unkeyed span can be charged together
after those checks. If finer traversal is needed to preserve the first
failure or visit key cells, the validator keeps its ordinary order.
Text accounting checks the per-value limit and byte count without
duplicating the borrowed string.

Cell admission checks the quotient of the remaining budget and the row
width before multiplication. The immutable input lives through all key
borrows. Allocation failures map to the enclosing checked limit outcome.

The [catalog tests](../../../tests/catalog_tests.cpp) cover exact byte
bounds, malformed shapes and accepted key witnesses. The
[V3 SQL publication model](v3-public-sql-publication.md) defines
the separate durable boundary.
