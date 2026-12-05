# Native replay and input review

GFS-EVID-NATIVE-REPLAY-REVIEW-20261205 extends revision
`2b0f60fa9d23ea6e6f948d805a4f864483cc48d1`. The verification host was Apple
M4 arm64, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0, CMake 4.5.1
and Ninja 1.13.2.

| Area | Oracle |
| --- | --- |
| CASE | Qualified operands using contextual identifiers agree with their quoted forms. Predicate forms using a column named `case` keep their original interpretation. |
| Paged row values | An exact stream bound reaches the checked reader. An extent incompatible with the schema is rejected before the overflow callback. The caller's byte budget retains diagnostic priority. |
| Verification replay | The recorded command preserves the working directory, exact arguments and child exit status. Test paths and arguments include spaces, apostrophes and literal shell metacharacters. A missing working directory prevents launch. |
| Test ownership | Clock-derived fixture names are replaced by exclusive native acquisition. A sibling fixture remains present when another owner is destroyed. Repeat concurrent writer, consolidation and VFS checks in one configured scratch parent. |

[Release](release-tests.log) · [ASan/UBSan](sanitizer-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Scratch isolation repetitions](scratch-repeat.log) ·
[Installed consumer](installed-consumer.log) · [Opt-in Metal](metal-tests.log) ·
[Source digests](SOURCE_SHA256SUMS)

Run the complete native Release and ASan/UBSan profiles with both
reference-enabled test options. For TSan, build `glifistore_race_checks`
and `glifistore_concurrent_writer_fault_tests`, then use CTest with
`-L '^concurrency$'` and separately `-R '^concurrent_writer_fault$'`.
Set `GLIFISTORE_TEST_DIRECTORY` to a common parent for repeat runs of
`concurrent_writer_fault`, `consolidation_interleaving` and `vfs`.
The native synchronization witness includes the scratch owner after installing
its native-call substitutions, so its original descriptor and retry oracle
still observes the intended calls.
The recorded commands and tests document these specific checks. Physical
durability and exhaustive timing and schedule coverage remain open.
