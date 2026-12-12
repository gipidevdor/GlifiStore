# Native contract review

GFS-EVID-NATIVE-CONTRACT-REVIEW-20261205 extends the
[previous correctness iteration](../native-correctness-iteration-local-2026-12-05/README.md).
The host was Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang
21.0.0, CMake 4.5.1 and Ninja 1.13.2.

| Area | Checked outcome |
| --- | --- |
| Tokenizer and parser | Exhaustion returns `limit` with an empty message. Forwarding a completed lexical diagnostic retains its text and byte offset at the same allocation cut as direct tokenization. |
| Worker executor | Factory and callback exhaustion return checked errors. Diagnostic exhaustion preserves validation, admission and callback error codes. Workers acknowledge the batch before callback storage is released, and the executor can accept another batch. |
| Consolidation | Serial and worker-backed preparation reject allocation cuts before publishing any layout or revision. A separate writer of the selected table can commit after each failed preparation. Successful consolidation publishes the revision and the older writer conflicts. |
| Pager | A truncated record header or partially transferred payload makes the owner require reopen even if an I/O diagnostic cannot allocate. The private payload buffer can fail with `limit` after a valid header while the owner stays usable. |
| Publication tooling | Mixed-case excluded text in publishable HTML, CSS, Doxygen, diagrams, SVG and public headers is rejected. The fixture checks source preservation and that Pages leaves previous output intact on rejection. |

The native regressions distinguish exhausted memory from an ordinary checked
rejection and check the resulting owner state. Linking the current parallel
tests against the preceding executor or consolidation object reproduces an
escaping `std::bad_alloc`. The SQL and pager regressions also fail with their
prior implementations. [Prior executor](prior-executor-tests.log) ·
[Prior consolidation](prior-consolidation-tests.log)

[Release](release-tests.log) · [ASan/UBSan](sanitizer-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Installed consumer](installed-consumer.log) · [Opt-in Metal](metal-tests.log) ·
[Site and API generation](pages-build.log) · [Source digests](SOURCE_SHA256SUMS)

## Replay

Use the native Release configuration with both reference-enabled test options.
Run the complete registered CTest suite. Repeat with Debug and ASan/UBSan,
setting `ASAN_OPTIONS=halt_on_error=1` and
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`. For the race profile, use
Debug with ThreadSanitizer alone, build `glifistore_race_checks` and
`glifistore_concurrent_writer_fault_tests`, then run CTest with
`TSAN_OPTIONS=halt_on_error=1` and `-L '^concurrency$'` followed by
`-R '^concurrent_writer_fault$'`. The separate Metal check enables
`GLIFISTORE_EXPERIMENTAL_METAL`, builds the filter, order and count test
targets, and runs CTest with `-L metal`. Set `CLANG_FORMAT` to the pinned
formatter when building an isolated source snapshot.

The checks cover the listed native outcomes. Exhaustive allocation failures,
complete interleavings and physical durability qualification remain open.
