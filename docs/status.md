# Assurance status

Generated from `engineering/project.json` by the C++23 assurance tool.
Metadata consistency is not proof of correctness or release acceptance.

GlifiStore is an architectural prototype. Certification: none. DAL: unassigned.

## Requirements

| ID | Requirement | Status |
| --- | --- | --- |
| GFS-FOUNDATION-001 | Checked codecs, bounded arena and vector-view primitives | locally_verified |
| GFS-SCALAR-001 | Standalone exact decimal and bounded Gregorian UTC values | locally_verified |
| GFS-PAGER-001 | Independent bounded pager and pinned LRU buffer pool | locally_verified |
| GFS-ARCH-001 | Shared prototype catalog and commit authority | locally_verified |
| GFS-SQL-001 | Bounded SQL subset and explicit unsupported syntax | locally_verified |
| GFS-GRAMMAR-001 | Bounded EBNF analysis and generated C++ metadata | locally_verified |
| GFS-TX-001 | Prototype snapshots, atomic statements and bounded commit outcomes | locally_verified |
| GFS-STORAGE-001 | Experimental LE snapshot/WAL codec and deterministic recovery cases | locally_verified |
| GFS-HTAP-001 | Manual row-delta/immutable-column snapshot visibility | locally_verified |
| GFS-OPT-001 | Measured optimizer, indexes and portable SIMD execution | planned |
| GFS-MACOS-001 | Complete functional relational HTAP product on macOS | planned |
| GFS-REPO-001 | Contributor guidance and reproducible installed-package verification | locally_verified |
| GFS-SQLSTANDARD-001 | SQL:2023 Core and explicitly selected optional conformance | planned |
| GFS-DETERMINISM-001 | Reproducible generation/builds and controlled verification replay | planned |
| GFS-ISO-GRAMMAR-001 | Pinned official SQL/Foundation grammar provenance and structural audit | locally_verified |
| GFS-ASSURE-001 | C++23 traceability metadata validation and scoped evidence | locally_verified |

## Gates

| ID | Gate | Status |
| --- | --- | --- |
| GFS-GATE-FOUNDATION | Verified integrated foundation, including transactional pager integration | open |
| GFS-GATE-SQL-CONFORMANCE | Verified SQL:2023 Core and declared optional feature conformance | open |
| GFS-GATE-MACOS-COMPLETE | Complete functional relational HTAP product on macOS | open |
| GFS-GATE-RELEASE | Release acceptance and qualified claims | open |

## Open hazards

- **GFS-HAZ-001** Acknowledged commit lost or recovered inconsistently: Physical power-loss, disk-full, partial I/O and all crash boundaries are not qualified; the standalone mutable pager is not integrated with SQL transaction WAL.
- **GFS-HAZ-002** Consolidation duplicates rows or invalidates active snapshots: Large concurrent consolidation and per-record MVCC lifetime campaigns remain open.
- **GFS-HAZ-003** Unbounded work or incorrect SQL result on adversarial input: Differential SQL, fuzz, malformed persistence and allocation fault campaigns remain incomplete.
- **GFS-HAZ-004** Prototype evidence mistaken for certification or complete functionality: Independent verification, tool qualification, structural coverage and full product acceptance remain open.

## Evidence

- **GFS-EVID-REPO-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple clang 21.0.0; C++23; CMake 4.5.0; Unix Makefiles; sanitizer Debug and Release; [record](../engineering/evidence/repository-foundation-2026-11-29/README.md).
- **GFS-EVID-MACOS-FIRST-20261129** failed on macOS 27.2.1 (26B131) arm64; Apple clang 21.0.0; C++23; CMake 4.5.0; Ninja Debug; ASan+UBSan; [record](../engineering/evidence/macos-local-2026-11-29/tests-first.log).
- **GFS-EVID-MACOS-20261129** passed on macOS 27.2.1 (26B131) arm64; Apple clang 21.0.0; C++23; CMake 4.5.0; Ninja Debug; ASan+UBSan; [record](../engineering/evidence/macos-local-2026-11-29/README.md).
- **GFS-EVID-ISO-GRAMMAR-20261129** passed on macOS 27.2.1 arm64; Apple clang 21.0.0; C++23; CMake 4.5.0; Ninja Debug; ASan+UBSan; [record](../engineering/evidence/sql-grammar-local-2026-11-29/README.md).
