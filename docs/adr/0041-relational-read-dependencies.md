# ADR 0041 — Observe the tables named in a relational query

Accepted on 2026-12-05 for GFS-TX-TABLE-001 and GFS-SQL-001.

An application can base a later write on join matches, a scalar subquery or
the absence of matching rows. Validating only the first FROM table would allow
a stale decision to commit after a second table changed. GlifiStore records
the base table names of every SELECT scope against the same pinned catalog,
before executing any clause. Aliases resolve within their query block.

Using syntactic dependencies makes validation independent of join order,
predicate short-circuiting, empty tables and execution optimizations. This
can cause a writing transaction to conflict on a source whose rows it never
needed. Applications receive the existing conflict outcome and may begin
another transaction. Read-only transactions still complete on their snapshot.

The existing table revision, dependency bound, serialized commit authority
and snapshot-file codec apply. The parser owns the source list through its
SELECT tree. A failure during observation leaves the admitted prefix in the
transaction's dependency set. The [transaction model](../spec/models/concurrent-table-writers.md)
defines that state and its verification obligations.
