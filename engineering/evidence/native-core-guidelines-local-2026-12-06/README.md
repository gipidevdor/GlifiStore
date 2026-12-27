# Native C++ Core Guidelines verification

GFS-EVID-NATIVE-CORE-GUIDELINES-20261206 records a native macOS arm64
verification of the [adopted policy](../../../docs/development/cpp23-policy.md)
and the code changes implementing it.

| Boundary | Verified obligation |
| --- | --- |
| Immutable publication | A publisher borrows a live lvalue owner. Allocation failure while creating a diagnostic preserves the selected error code. Rejected publication and acquisition leave the prior generation and reader-slot state usable. |
| SQL parser and JOIN | Lookahead stays within the token span, including truncated input, and keeps the first diagnostic. Resolved JOIN labels travel with the rewritten selection. A table operand borrows an lvalue table under the existing catalog lifetime. |
| CLI input and delta rows | The reader owns both reusable buffers. The temporary line view expires at the next read or at destruction. Packed and mapped delta blocks carry their owner or resource into the common deleter. |
| Storage and catalog codecs | Checked byte ranges carry their extent through copying and alias detection. Adjacent ranges may be used together. Narrowing occurs on an admitted value and integer wire widths stay explicit. |
| Build and analysis | The native compiler rejects implicit fallthrough. The scoped C++23 checker rejects direct `detach` calls in concurrency sources and headers. The analysis profile verifies its configuration before it builds. |

The [negative analysis fixture](probes/analyzer-rejection.cpp) is deliberately
rejected for each of the eight added checks. It covers a discarded RAII
temporary, an implicit converting constructor, a conditional destructor
exception specification evaluating to false, removal of const qualification,
a static downcast, union member access, an unscoped enum and a base-class
destructor. The native policy self-test checks acceptance and rejection of
direct detached-worker spellings at their documented lexical boundary.

## Reproduction

Reconstruct the exact [preceding domain-ownership source](../native-domain-ownership-local-2026-12-06/README.md)
through `domain-ownership.patch`, then apply `core-guidelines.patch` from this
directory. Verify `SOURCE_SHA256SUMS` from the source root. The manifest covers
the tested source, models and build configuration. The evidence index and its
generated status are recorded after the checks.

Configure native CMake with Ninja and the pinned formatter. Use Release with
the external reference tests enabled. Use Debug and `GLIFISTORE_SANITIZERS=ON`
for the second full test run, with `ASAN_OPTIONS=halt_on_error=1` and
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`. Build the default target in
both profiles and run CTest with `--no-tests=error --output-on-failure`.
Run the installed-package consumer against the Release build with
`cmake -DBUILD_DIR=BUILD_DIR -P scripts/verify-install.cmake`.

In a Debug build with `GLIFISTORE_THREAD_SANITIZER=ON`, build
`glifistore_race_checks` and `glifistore_concurrent_writer_fault_tests`. Run CTest
with `TSAN_OPTIONS=halt_on_error=1`, `--parallel 1` and `-L '^concurrency$'`,
then run the separate `-R '^concurrent_writer_fault$'` selection.

Configure another Debug build with `GLIFISTORE_STATIC_ANALYSIS=ON` and build
`glifistore_static_checks`. Run `glifistore_cpp23_policy --self-test` and
`glifistore_cpp23_policy --jobs 4 "$PWD"` from the Release build. Exercise the
negative analysis fixture with the installed clang-tidy from that profile.

    clang-tidy --quiet --config-file="$PWD/.clang-tidy" \
      engineering/evidence/native-core-guidelines-local-2026-12-06/probes/analyzer-rejection.cpp \
      -- -std=c++23 -isysroot "$(xcrun --show-sdk-path)"

Run `scripts/dev.sh format`, `scripts/dev.sh format-check` and
`cmake -P scripts/check-documentation.cmake`. Generate the runtime guide and
native API with `cmake -P scripts/build-pages.cmake` in an isolated source tree.

The evidence covers the admitted native profiles and scoped rules above.
The deliberate conversions at the Darwin `iovec` boundary and the packed
delta owner transfer retain local rationale. Broader lifetime, invariant and
concurrency obligations remain subject to model and code review.

## Native records

[Release](release-tests.log) and [ASan/UBSan](sanitizers-tests.log) each ran
91 tests. The [ThreadSanitizer](races-tests.log) selection has 14 CTest
entries and the [writer fault](races-writer-tests.log) runs separately.
The [installed consumer](installed-consumer.log) passed. The
[analysis build](analysis.log) and [negative analysis fixture](analyzer-rejection.log)
record the new diagnostics. The [native source policy](native-policy.log)
passed its self-tests and checked 170 owned source files. The [documentation
build](doxygen.log) produced the native API and runtime guide.
