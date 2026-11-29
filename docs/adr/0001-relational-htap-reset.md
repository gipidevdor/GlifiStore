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

The first executable baseline may use whole-catalog immutable snapshots and full
snapshot serialization to validate integration. These are prototype limits, not the
final paged storage, record-level MVCC or performance architecture.

## Compatibility and recovery

The previous persistence v1, wire v2, paired Reader/Writer runtime, routing,
tombstones, client outcomes and ABI are retired together. The new file magic and
format identify a distinct relational database. Old stores are not opened or
silently migrated. There is no compatibility or import promise.

The initial reset temporarily archived the former tracked tree, including five
pre-existing local modifications. On 2026-11-29 the maintainer explicitly requested
removal of all earlier commits and archive references. The current relational
baseline is therefore retained as a single root commit. No old server or alternate
runtime remains part of the current build; old evidence cannot close a gate for
the relational engine.

## Consequences

The new engine needs fresh specifications, requirements, tests and assurance
records. B+Tree/Hash/ART, compression, optimizer, SIMD, background consolidation and
AUTO remain unproven until their acceptance evidence exists. The assurance process
is inspired by DO-178C and database testing practices; it confers no aviation
certification,
DAL assignment, qualified tooling or measured performance advantage.

See [architecture](../architecture.md), [assurance](../assurance.md),
[requirements](../../engineering/project.json) and [storage v1](../spec/storage-v1.md).
