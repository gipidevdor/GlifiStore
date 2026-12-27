# Native admission review

GFS-EVID-NATIVE-ADMISSION-REVIEW-20261205 compares the tested changes with
revision `95fc983c3a7f581a41f12fe2e8ca4bf2aa4ecd50`. The host was Apple M4
arm64, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0, CMake 4.5.1
and Ninja 1.13.2.

| Area | Checked outcome |
| --- | --- |
| SQL quantifiers | Admit contextual predicate words in the projection following `ALL` or `DISTINCT` when the next token ends, aliases or qualifies that name. Keep the existing predicate interpretation when those words actually introduce operands. |
| Parameter borrowing | Pass one `Value` lvalue through the existing span API. Its 1 MiB TEXT is admitted by both public execute adapters with ordinary allocations capped at 64 KiB. Syntax keeps priority over validation of an oversized cell. The prior adapter fails this allocation ceiling. |
| Pager geometry | Admit the exact maximum extent and partial free tails. Reject one byte beyond the maximum with no file mutation. Reallocation clears a reused record before issuing the next page. [ADR 0040](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/adr/0040-pager-file-extent.md) records the reopen contract. |
| Package verification | Reject absolute and escaping destinations before installation. Accepted nested locations with spaces remain inside the temporary prefix. Inherited installation settings cannot redirect or symlink staged files. |
| Parallel fault fixtures | Acquire an exclusive per-process directory inside the configured test root. The writer-fault and consolidation suites can start together without competing for the same path. |

The new SQL and pager cases reproduce their failures on the prior revision.
The parameter control compiles the current engine test against the prior
variadic adapter and links the common engine libraries.
[Prior parameter control](prior-value-tests.log)

An initial ASan/UBSan run observed a fixture directory collision. The final
profiles use exclusive directory creation and rerun the affected suites with
parallel test scheduling. [Initial fixture failure](prior-scratch-collision.log)

[Release](release-tests.log) · [ASan/UBSan](sanitizer-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Installed consumer](installed-consumer.log) · [Opt-in Metal](metal-tests.log) ·
[Source digests](SOURCE_SHA256SUMS)

Use the native Release configuration with both reference-enabled test options.
Repeat with Debug and ASan/UBSan with both sanitizers configured to stop on an
error. The race profile uses Debug with ThreadSanitizer, the
`glifistore_race_checks` and `glifistore_concurrent_writer_fault_tests` targets,
and the CTest selections `-L '^concurrency$'` and `-R '^concurrent_writer_fault$'`.
Packaging uses `scripts/verify-install.cmake` with the tested build directory.
The opt-in Metal profile uses Release with `GLIFISTORE_EXPERIMENTAL_METAL`,
the filter, order and count test targets, and CTest `-L '^metal$'`.
The listed checks do not qualify physical durability or complete SQL conformance.
