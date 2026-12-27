# Repository correctness and security review

GFS-EVID-REPOSITORY-ROBUSTNESS-20261205 records local verification for
GFS-TX-001, GFS-TX-TABLE-001, GFS-CLI-001, GFS-PAGER-001,
GFS-V3-FILE-FOUNDATION-001 and GFS-V3-OFFLINE-IMPORT-001.

The review on 2026-12-05 examined the local working tree based on
`0e341d395f8a9ef6a1cbd41b66510851438b9e2b`. The native host was Apple M4 with
macOS 27.2.1 (26B131), arm64, SDK 27.2, Apple Clang 21.0.0 (clang-2100.4.1.1),
CMake 4.5.1 and Ninja 1.13.2.

The managed Codex Security workbench declined the scan because the checkout
history did not match the scan target. The local review used defensive source
inspection and native correctness checks with synthetic data.
[Security policy](../../../SECURITY.md)

## Defensive source review

| Boundary | Obligations examined |
| --- | --- |
| Public C++ input | Typed value conversion, TEXT admission before copying, synchronous borrowed spans, exception mapping and private transaction preservation. [Engine model](../../../docs/spec/models/engine-concurrency.md) |
| SQL frontend and execution | Lexer and parser bounds, relational and LATERAL scopes, execution and mutation work limits, temporal and JSON handling, and admission to SIMD and optional Metal paths. [SQL conformance](../../../docs/spec/sql-conformance.md) · [LATERAL model](../../../docs/spec/models/sql-lateral.md) |
| Catalog and transaction authority | Pinned generation lifetime, dependencies through joined and nested SELECT sources, disjoint merge, rollback on conflict, bounded commit preparation and publication after persistence. [Concurrent table writers](../../../docs/spec/models/concurrent-table-writers.md) |
| Ownership and concurrency | Immutable publication and retired owners, worker admission and cancellation, acknowledgement before borrowed batch release, single-producer/single-consumer queue ownership, page frame pin lifetime and arena lifetime. [Engine model](../../../docs/spec/models/engine-concurrency.md) · [Buffer pool model](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/models/buffer-pool-index.md) |
| Storage and recovery | Legacy snapshot and WAL framing and recovery, v3 page admission and redo, catalog traversal and typed row bounds, and the independent pager, index and BIGINT column block. [File model](../../../docs/spec/models/v3-file-foundation.md) |
| Filesystem authority | Native path and lock admission, checked offsets, temporary import ownership and staged namespace publication. [Offline import model](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/models/v3-import-publication.md) |
| CLI result and diagnostic presentation | Independent terminal detection on each stream and byte admission for dynamic text, with an ordered pass over printable UTF-8 and checked handling of buffered output. [CLI session model](../../../docs/spec/models/cli-session.md) |
| Build, tooling and publication | CMake profiles and tool argument handling, bounded grammar/XML/SQL logic/assurance tooling, staged package and Pages generation, read-only pull request permissions, pinned workflow actions and isolated deployment. The local filename review covered common credential file formats. [Build guidance](../../../docs/development/building.md) · [Workflows](../../../.github/workflows) |

## Correctness witnesses

- The typed adapter checks the size of boxed TEXT before making a copy. Checked
  rejection and exception paths preserve their chosen error when exhausted memory
  prevents writing its diagnostic. `borrowed_value_parameter` and
  `rejected_parameter_contract` check the exact TEXT limit, diagnostic order,
  unsigned BIGINT range, missing character-array terminator and retained private
  data in both `Database` and `Transaction`.
  [Engine tests](../../../tests/engine_tests.cpp)
- `checked_allocation_failures` commits one of two same-table writers, then exhausts
  allocation at the stale writer's commit. It checks `conflict` with an empty
  diagnostic, a subsequent `closed` result and the exact published value.
  [Transaction model](../../../docs/spec/models/engine-concurrency.md) · [Allocation tests](../../../tests/engine_tests.cpp)
- The v3 create, commit and offline import witnesses exhaust diagnostic
  allocation at selected I/O boundaries. They check the phase-appropriate
  result, poisoned-owner behavior where applicable, the resulting file state
  and reopen. [V3 file model](../../../docs/spec/models/v3-file-foundation.md) ·
  [Paged fault tests](../../../tests/paged_storage_tests.cpp) ·
  [Historical offline import test source](https://github.com/gipidevdor/GlifiStore/blob/45014c6cdfd18e87993ea97e39e6fb58bed54272/tests/offline_import_tests.cpp)
- `pager_admission_allocation_failure` checks the selected factory and operation
  results when memory is exhausted, the retained allocation map and exact page
  contents. [Pager tests](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/tests/page_tests.cpp)
- Process checks compare CLI text on a directly attached UTF-8 terminal and
  redirected output. Terminal presentation addresses decoded control code
  points. The checks cover a tab embedded in a TEXT cell or diagnostic and
  preserve printable UTF-8. Printable Unicode can still be visually ambiguous.
  Pipes and files use byte-stream output. [CLI process checks](../../../cmake/CheckCliSession.cmake) ·
  [CLI session model](../../../docs/spec/models/cli-session.md)
- The local Pages build with Doxygen 1.18.0 passed after documenting the public
  `Join` and `TableReference` enums. [SQL AST header](../../../include/glifistore/sql/ast.hpp) ·
  [Local Pages build](pages-preview.log)

## Native verification

Run the pinned formatter and its check mode, the documentation gate,
`cmake -P scripts/build-pages.cmake`, `scripts/dev.sh verify` and
`scripts/dev.sh races` with the native Apple toolchain. The separate scoped
analysis uses `scripts/dev.sh analyze` with Homebrew LLVM 23.1.6.

- ASan/UBSan passed 87 of 87 CTest entries in 66.98 seconds.
  [Test output](verify-tests.log) · [Invocation](verify-tests.log.command)
- ThreadSanitizer passed 13 of 13 CTest entries in 68.62 seconds.
  [Test output](races-tests.log) · [Invocation](races-tests.log.command)
- The standalone installed-package consumer passed its quickstart test.
  [Consumer output](verify-consumer.log) · [Invocation](verify-consumer.log.command)
- The C++23 policy gate checked 156 owned native source files. Local workflow
  validation passed with actionlint 1.7.12. [Build output](verify-build.log) ·
  [Build invocation](verify-build.log.command) · [Workflow output](verify-workflows.log) ·
  [Workflow invocation](verify-workflows.log.command)
- The pinned formatting check passed. [Formatting output](verify-format.log) ·
  [Invocation](verify-format.log.command)
- Scoped clang-tidy analysis passed with Homebrew LLVM 23.1.6.
  [Analysis build](analyze-build.log) · [Build invocation](analyze-build.log.command) ·
  [Tool version](analyze-tool-version.log) · [Version invocation](analyze-tool-version.log.command)
- The documentation and assurance gates passed after evidence registration.
  [Documentation](documentation.log) · [Assurance](assurance.log)

This evidence is scoped to the listed source paths and native checks. Hosted
CI and Pages execution, additional allocation and I/O cuts, concurrent
schedules, platform qualification and physical power-loss outcomes remain open.
[Source digests](SOURCE_SHA256SUMS) · [Artifact digests](SHA256SUMS)
