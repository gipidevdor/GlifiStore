# Native input and lifetime review

GFS-EVID-NATIVE-INPUT-LIFETIME-20261205 extends revision
`09b8e42b56c5296956318efa4c43e5bc67171973`. The verification host was Apple
M4 arm64, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0, CMake 4.5.1
and Ninja 1.13.2.

| Area | Oracle |
| --- | --- |
| TEXT arguments | Check mutable and const character arrays, raw pointers, NULL and explicit byte views. An exact-limit terminator is admitted. Missing terminators fail without changing earlier private or published rows. The C++23 contract inventory includes the checked array overload. |
| CASE | Retain the selected-arm order, first error, logical TEXT work and owning results. A scalar predicate borrows the stable selected cell under the documented row-retention guard. |
| Buffer and pager | Exercise diagnostic allocation exhaustion, detached staging and retry. Existing error codes survive absent diagnostics. A rejected poisoned read leaves the destination unchanged. |
| Verification entry point | Empty suites fail through both forms of the development command. A populated fixture and a genuinely failed test retain the usual CTest results. |
| Pages | A generator failure preserves the previous public directory. The success fixture installs the complete replacement and removes its staging tree. The native run also generates the site and API with the real generators. |

[Release](release-tests.log) · [ASan/UBSan](sanitizer-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Installed consumer](installed-consumer.log) · [Opt-in Metal](metal-tests.log) ·
[Native Pages generation](pages-native.log) · [Source digests](SOURCE_SHA256SUMS)

Use the native Release configuration with both reference-enabled test options.
Run the complete Debug ASan/UBSan profile with both sanitizers configured to
stop on error. For the separate ThreadSanitizer profile, build
`glifistore_race_checks` and `glifistore_concurrent_writer_fault_tests`, then
run CTest with `-L '^concurrency$'` and separately
`-R '^concurrent_writer_fault$'`. Build the filter, order and count tests with
`GLIFISTORE_EXPERIMENTAL_METAL` and run `-L '^metal$'` in Release. The package
and Pages checks use their existing CMake entry points in a private build tree.

The paired CASE measurements have a separate
[record](../native-case-borrow-local-2026-12-05/README.md). Local fault and
sanitizer witnesses cover the listed boundaries. Complete schedule coverage
and physical durability remain open.
