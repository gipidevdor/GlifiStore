# Storage and execution consolidation

GFS-EVID-LEGACY-CONSOLIDATION-20261206 records a native macOS arm64
iteration on the checked storage, SQL and tooling paths. The preceding
source is `302470ae7b8e69df77ff23c643cae66985e73580`.

| Boundary | Change and checked behavior |
| --- | --- |
| V2 open and offline migration | One recovered-catalog decoder owns generation and layout admission. Live open keeps its physical witnesses. Import preserves the logical catalog and clears the source physical addresses. Source copy and live recovery share the same WAL envelope and guarded scratch allocation. |
| V3 reference geometry | The wire, replay, file reader and private mutation planners use one checked ID, birth and anchor rule. Each caller retains its role and order guards. |
| V3 row replacement | The private planner checks copied links against the captured path. Row and non-routed branch aliases return corruption with no additional read, including when allocating the diagnostic fails. |
| V3 page pins | The bytes borrow requires a live lvalue pin. The compile-time witness accepts lvalue owners and rejects temporary owners. |
| SQL and CLI | SELECT delegates to one const reader from both dispatch routes. The executor transfers existing errors, and the CLI dispatch returns an explicit closing outcome for `.quit`. |
| SQL logic tooling | A cursor consumes the admitted script extent, typed flags carry engine eligibility, and shared labels retain one result witness. The differential checks exact output, diagnostic and exit status under both reference build modes. |

[Offline import checks](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/legacy-consolidation-local-2026-12-06/import-checks/README.md) include a WAL above the
retired 4,096-frame limit, exact and insufficient scratch budgets, the live
ceiling plus one byte, and diagnostic exhaustion. The source pair remains
intact. The [SQL and CLI checks](frontend-checks.log) demonstrate the
preceding failures and current results. The [SQL logic differential](logic-checks/differential.log)
covers 13 pinned scripts and 155 generated cases.
The [preceding planner check](v3-prior.log) substitutes the exact old row
replacement implementation while using the current alias fixture.

The [final integration gates](../../../docs/roadmap.md#final-integration-gates)
retain the active v2 file writer until live v3 supports the admitted SQL
and data shapes. Composite-key migration, SQL publication and durable
retirement remain required for the cutover. The importer continues to
recover v2 source data in a private copy.

## Reproduction

Archive the preceding source, apply `consolidation.patch` and verify
`SOURCE_SHA256SUMS` from the resulting source root. The reverse patch checks
that the same source delta describes the tested files.

Use native CMake with Ninja and the pinned formatter. Build the default
Release and Debug with `GLIFISTORE_SANITIZERS=ON`, enabling the external
reference tests in both. Run CTest with `--output-on-failure --no-tests=error`.
Set `ASAN_OPTIONS=halt_on_error=1` and
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1` for the instrumented run.
Check the installed consumer with `cmake -DBUILD_DIR=BUILD_DIR -P scripts/verify-install.cmake`.

Build `glifistore_race_checks` and `glifistore_concurrent_writer_fault_tests`
in Debug with `GLIFISTORE_THREAD_SANITIZER=ON`. Run serial CTest with
`TSAN_OPTIONS=halt_on_error=1`, first with `-L '^concurrency$'` and then with
`-R '^concurrent_writer_fault$'`. In a separate build with
`GLIFISTORE_STATIC_ANALYSIS=ON`, build `glifistore_static_checks`.

Run `scripts/dev.sh format`, `scripts/dev.sh format-check` and
`cmake -P scripts/check-documentation.cmake`. Generate the runtime guide and
native API with `cmake -P scripts/build-pages.cmake` in an isolated source tree.

## Verification records

The [Release](release-tests.log) and [ASan/UBSan](sanitizers-tests.log)
profiles each passed 91 tests. [ThreadSanitizer](races-tests.log) passed
14 CTest entries and the separate [writer fault](races-writer-tests.log)
selection. The [static analysis gate](analysis-final.log) and
[runner analysis](runner-analysis.log) passed. The [native source policy](native-policy.log),
[installed consumer](installed-consumer.log), [pinned formatter](format.log)
and [documentation build](doxygen.log) retain their native results here.
