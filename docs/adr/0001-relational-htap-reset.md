# ADR 0001: Replace the key-value server with a relational embedded HTAP engine

- Status: accepted for prototype implementation
- Date: 2026-11-29
- Authority: explicit user instruction to replace the project; name remains GlifiStore

## Decision

Replace the previous sharded key-value server with a new C++23 relational embedded
HTAP architecture. Keep the GlifiStore name, BSD license and current project contents. Organize
Grammar, Storage and Engine as independent components, integrated under one catalog,
one transaction authority and one versioned persistence format.

Use a row-oriented delta and immutable column segments rather than maintaining two
complete independently committed databases. Reserve ROW, COLUMN and HYBRID table
modes; defer AUTO. Begin with Snapshot Isolation as the target and keep Serializable
explicitly separate. Use a separate WAL before considering an integrated log.

## Compatibility and recovery

The relational database owns file admission and recovery under the
[V3 cutover decision](0048-v3-sql-cutover.md). Open requires a checked V3
envelope and rejects unsupported formats before accessing their WAL.

## Consequences

The new engine needs fresh specifications, requirements, tests and assurance
records. B+Tree/Hash/ART, compression, optimizer, SIMD, background consolidation and
AUTO remain unproven until their acceptance evidence exists. The assurance process
is inspired by DO-178C and database testing practices; it confers no aviation
certification,
DAL assignment, qualified tooling or measured performance advantage.

See [architecture](../architecture.md), [assurance](../assurance.md),
[requirements](../../engineering/project.json) and [storage V3](../spec/storage-v3.md).
