# Native codebase review

GFS-EVID-NATIVE-CODEBASE-REVIEW-20261206 records the checked outcomes of
this iteration on native macOS arm64.

| Area | Refinement and witness |
| --- | --- |
| SQL | JSON path selection stops after a confirmed match and still validates the entire document. The [differential oracle](sql-oracle/json-oracle.log) compares 20,208 outputs covering truncated documents, malformed characters, duplicate keys and depth limits. |
| Pager | Superblock validation borrows both bounded bitmaps and allocates ownership only for the selected copy after the extent checks. Fixed fields use the checked little-endian codec. The [pager checks](pager-checks/README.md) cover allocation rejection, retry, the first corruption diagnostic and the subsequent poisoned state. |
| Darwin VFS | Optional error text preserves the selected category under memory exhaustion. The [native I/O checks](runtime-checks/README.md) include a transferred prefix, synthetic EINTR followed by EIO at full sync and reuse of the descriptor. |
| Engine | Open errors transfer their existing diagnostics. Invalid options, rejected cached non-SELECT syntax and closed handles preserve their codes when text cannot allocate. The fault test checks the final live catalog state. The [prior-engine witness](engine-prior.log) reproduces the invalid-option failure with the authenticated preceding database translation unit. |
| PMR | The arena owns raw byte storage without an eager zero-fill. Exact-fit, large rejection, caller initialization and reset use the same fixed budget and high-water rules. |
| Tooling | Platform header classification scans bounded directory components without constructing a new string for each rule. Self-tests check normalization, an embedded native directory and similar admitted names. |

The relevant models are [structured predicates](../../../docs/spec/models/structured-predicates.md),
[page read staging](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/models/page-read-staging.md),
[storage foundation](../../../docs/spec/models/storage-foundation.md),
[native I/O](../../../docs/spec/models/native-io-admission.md),
[engine concurrency](../../../docs/spec/models/engine-concurrency.md) and
[frontend tooling](../../../docs/spec/models/frontend-tooling.md).

## Reproduction

Reconstruct the [preceding verified tree](../native-core-guidelines-local-2026-12-06/README.md)
through `core-guidelines.patch` and verify its source digest list. Apply
`review.patch` from this directory. Verify `SOURCE_SHA256SUMS` from the source
root. Build C++23 with native macOS CMake, Ninja, and the pinned formatter.

Build the default target in Release and in Debug with
`GLIFISTORE_SANITIZERS=ON`, enabling the external reference tests in both.
Run CTest with `--output-on-failure --no-tests=error`. Set
`ASAN_OPTIONS=halt_on_error=1` and
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1` for the Debug run.
Check the installed consumer with `cmake -DBUILD_DIR=BUILD_DIR -P scripts/verify-install.cmake`.

Build `glifistore_race_checks` and `glifistore_concurrent_writer_fault_tests`
in Debug with `GLIFISTORE_THREAD_SANITIZER=ON`. Run CTest serially with
`TSAN_OPTIONS=halt_on_error=1`, first with `-L '^concurrency$'`, then with
`-R '^concurrent_writer_fault$'`. In a separate build with
`GLIFISTORE_STATIC_ANALYSIS=ON`, build `glifistore_static_checks`.

Run `scripts/dev.sh format`, `scripts/dev.sh format-check` and
`cmake -P scripts/check-documentation.cmake`. Generate the runtime guide and
native API with `cmake -P scripts/build-pages.cmake` in an isolated source tree.

The native sync injection exercises call order and reporting. The two
source digests and the standalone witnesses distinguish the checked builds.

## Verification records

The [Release](release-tests.log) and [ASan/UBSan](sanitizers-tests.log) profiles
each passed 91 tests. [ThreadSanitizer](races-tests.log) passed 14 CTest
entries and the separate [writer fault](races-writer-tests.log) selection.
The [installed consumer](installed-consumer.log), [static analysis](analysis.log),
[native source policy](native-policy.log), [format check](format.log) and
[documentation build](doxygen.log) retain their native results here.
